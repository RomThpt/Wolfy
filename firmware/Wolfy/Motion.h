#pragma once

#include <Arduino_Nesso_N1.h>
#include "Application.h"
#include "Board.h"

namespace wolfy {

// The apps share one Bosch device. Initializing a second
// instance would reset the other tool's configuration.
class Motion {
public:
    explicit Motion(Registers<TwoWire>& registers) : registers_(registers) {}

    bool start() { return enable(1); }
    bool startGyro() { return enable(2); }

private:
    static void accelerometer(bmi2_sens_config& cfg) {
        cfg.type = BMI2_ACCEL;
        cfg.cfg.acc.bwp = BMI2_ACC_OSR2_AVG2;
        cfg.cfg.acc.odr = BMI2_ACC_ODR_25HZ;
        cfg.cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;
        cfg.cfg.acc.range = BMI2_ACC_RANGE_4G;
    }

    static void gyroscope(bmi2_sens_config& cfg) {
        cfg.type = BMI2_GYRO;
        cfg.cfg.gyr.bwp = BMI2_GYR_OSR2_MODE;
        cfg.cfg.gyr.odr = BMI2_GYR_ODR_50HZ;
        cfg.cfg.gyr.filter_perf = BMI2_PERF_OPT_MODE;
        cfg.cfg.gyr.range = BMI2_GYR_RANGE_500;
        cfg.cfg.gyr.ois_range = BMI2_GYR_OIS_2000;
    }

public:
    Sample read(float& x, float& y, float& z) {
        bmi2_sens_data data{};
        uint8_t status;
        if (!sample(data, status)) return Sample::Error;
        if (!(status & BMI2_DRDY_ACC_MASK)) return Sample::Pending;
        convert(data, x, y, z);
        return Sample::Fresh;
    }

    // One Bosch burst consumes both data-ready flags. Capture the flags
    // first so 50 Hz gyro polls never forward a stale 25 Hz conversion.
    MotionReading readMotion() {
        MotionReading reading;
        bmi2_sens_data data{};
        uint8_t status;
        if (!sample(data, status)) {
            reading.gyro = reading.accel = Sample::Error;
            return reading;
        }
        if (status & BMI2_DRDY_GYR_MASK) {
            reading.gyro = Sample::Fresh;
            constexpr float dps = 500.0f / 32768;
            reading.speed = data.gyr.z * dps;
            // Rotate about the vertical axis to point horizontally and
            // vice versa. Verify mounting and signs with the pointer test.
            reading.horizontal = -data.gyr.x * dps;
            reading.vertical = -data.gyr.y * dps;
        }
        if (status & BMI2_DRDY_ACC_MASK) {
            reading.accel = Sample::Fresh;
            convert(data, reading.x, reading.y, reading.z);
        }
        return reading;
    }

    bool stop() {
        if (!count_) return true;
        if (bmi2_sensor_disable(sensors_, count_, &device_) != BMI2_OK) {
            initialized_ = false;
            return false;
        }
        count_ = 0;
        return true;
    }

private:
    static void convert(const bmi2_sens_data& data, float& x, float& y, float& z) {
        // Assume +X right, +Y up in portrait. Verify mounting with W06.
        x = -data.acc.y / 8192.0f;
        y = -data.acc.x / 8192.0f;
        z = data.acc.z / 8192.0f;
    }

    bool initialize() {
        device_ = {};
        device_.intf = BMI2_I2C_INTF;
        device_.intf_ptr = &registers_;
        device_.read_write_len = 64;
        device_.read = [](uint8_t reg, uint8_t* bytes, uint32_t n, void* context) -> int8_t {
            auto& regs = *static_cast<Registers<TwoWire>*>(context);
            return regs.read(BMI2_I2C_PRIM_ADDR, reg, bytes, n) ? 0 : -1;
        };
        device_.write = [](uint8_t reg, const uint8_t* bytes, uint32_t n, void* context) -> int8_t {
            auto& regs = *static_cast<Registers<TwoWire>*>(context);
            return regs.write(BMI2_I2C_PRIM_ADDR, reg, bytes, n) ? 0 : -1;
        };
        device_.delay_us = [](uint32_t us, void*) { delayMicroseconds(us); };

        return bmi270_init(&device_) == BMI2_OK;
    }

    bool enable(uint8_t count) {
        if (!stop()) return false;
        if (!initialized_ && !initialize()) return false;
        bmi2_sens_config cfg[2]{};
        accelerometer(cfg[0]);
        gyroscope(cfg[1]);
        initialized_ = bmi2_set_sensor_config(cfg, count, &device_) == BMI2_OK;
        if (!initialized_) return false;
        count_ = count;
        // Discard any unread conversion from the previous visit.
        bmi2_sens_data discard{};
        if (bmi2_sensor_enable(sensors_, count_, &device_) == BMI2_OK &&
            bmi2_get_sensor_data(&discard, &device_) == BMI2_OK) return true;
        stop();
        initialized_ = false;
        return false;
    }

    bool sample(bmi2_sens_data& data, uint8_t& status) {
        if (!initialized_ || !count_ || bmi2_get_status(&status, &device_) != BMI2_OK)
            return false;
        const auto mask = BMI2_DRDY_ACC_MASK | (count_ == 2 ? BMI2_DRDY_GYR_MASK : 0);
        return !(status & mask) || bmi2_get_sensor_data(&data, &device_) == BMI2_OK;
    }

    Registers<TwoWire>& registers_;
    bmi2_dev device_{};
    uint8_t sensors_[2]{BMI2_ACCEL, BMI2_GYRO};
    uint8_t count_ = 0;
    bool initialized_ = false;
};

} // namespace wolfy
