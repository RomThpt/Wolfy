#pragma once

#include <Arduino_Nesso_N1.h>
#include "Application.h"
#include "Board.h"

namespace wolfy {

// Level and the companion share one Bosch device. Initializing a second
// instance would reset the other tool's configuration.
class Motion {
public:
    explicit Motion(Registers<TwoWire>& registers) : registers_(registers) {}

    bool start() {
        bmi2_sens_config cfg{};
        cfg.type = BMI2_ACCEL;
        cfg.cfg.acc.bwp = BMI2_ACC_OSR2_AVG2;
        cfg.cfg.acc.odr = BMI2_ACC_ODR_25HZ;
        cfg.cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;
        cfg.cfg.acc.range = BMI2_ACC_RANGE_4G;
        return enable(cfg);
    }

    bool startGyro() {
        bmi2_sens_config cfg{};
        cfg.type = BMI2_GYRO;
        cfg.cfg.gyr.bwp = BMI2_GYR_OSR2_MODE;
        cfg.cfg.gyr.odr = BMI2_GYR_ODR_50HZ;
        cfg.cfg.gyr.filter_perf = BMI2_PERF_OPT_MODE;
        cfg.cfg.gyr.range = BMI2_GYR_RANGE_500;
        cfg.cfg.gyr.ois_range = BMI2_GYR_OIS_2000;
        return enable(cfg);
    }

    Sample read(float& x, float& y, float& z) {
        bmi2_sens_data data{};
        const auto result = sample(BMI2_ACCEL, BMI2_DRDY_ACC_MASK, data);
        if (result != Sample::Fresh) return result;
        // Assume +X right, +Y up in portrait. Verify mounting with W06.
        x = -data.acc.y / 8192.0f;
        y = -data.acc.x / 8192.0f;
        z = data.acc.z / 8192.0f;
        return Sample::Fresh;
    }

    Sample readGyro(float& zDegreesPerSecond) {
        bmi2_sens_data data{};
        const auto result = sample(BMI2_GYRO, BMI2_DRDY_GYR_MASK, data);
        if (result == Sample::Fresh) zDegreesPerSecond = data.gyr.z * (500.0f / 32768);
        return result;
    }

    bool stop() {
        if (active_ == none) return true;
        if (bmi2_sensor_disable(&active_, 1, &device_) != BMI2_OK) {
            initialized_ = false;
            return false;
        }
        active_ = none;
        return true;
    }

private:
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

    bool enable(bmi2_sens_config& cfg) {
        if (!stop()) return false;
        if (!initialized_ && !initialize()) return false;
        initialized_ = bmi2_set_sensor_config(&cfg, 1, &device_) == BMI2_OK;
        if (!initialized_) return false;
        active_ = cfg.type;
        // Discard any unread conversion from the previous visit.
        bmi2_sens_data discard{};
        if (bmi2_sensor_enable(&active_, 1, &device_) == BMI2_OK &&
            bmi2_get_sensor_data(&discard, &device_) == BMI2_OK) return true;
        stop();
        initialized_ = false;
        return false;
    }

    Sample sample(uint8_t sensor, uint8_t ready, bmi2_sens_data& data) {
        uint8_t status;
        if (!initialized_ || active_ != sensor || bmi2_get_status(&status, &device_) != BMI2_OK)
            return Sample::Error;
        if (!(status & ready)) return Sample::Pending;
        return bmi2_get_sensor_data(&data, &device_) == BMI2_OK ? Sample::Fresh : Sample::Error;
    }

    static constexpr uint8_t none = 0xff;
    Registers<TwoWire>& registers_;
    bmi2_dev device_{};
    uint8_t active_ = none;
    bool initialized_ = false;
};

} // namespace wolfy
