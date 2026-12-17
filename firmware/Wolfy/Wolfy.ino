#include <Arduino_Nesso_N1.h>
#include "Application.h"
#include "Board.h"
#include "Screens.h"

namespace {
wolfy::Registers<TwoWire> registers(Wire);
wolfy::Controls controls;
wolfy::Application app;
NessoDisplay display;
LGFX_Sprite frame(&display);
bool buffered = false;
bool displayReady = false;
int backlight = -1;

// The Arduino BMI270 wrapper does not report short reads. Use its bundled
// Bosch driver with checked transfers and enable only the accelerometer.
class Accelerometer {
public:
    bool start() {
        if (!configured_) {
            device_ = {};
            device_.intf = BMI2_I2C_INTF;
            device_.read_write_len = 64;
            device_.read = [](uint8_t reg, uint8_t* bytes, uint32_t n, void*) -> int8_t {
                return registers.read(BMI2_I2C_PRIM_ADDR, reg, bytes, n) ? 0 : -1;
            };
            device_.write = [](uint8_t reg, const uint8_t* bytes, uint32_t n, void*) -> int8_t {
                return registers.write(BMI2_I2C_PRIM_ADDR, reg, bytes, n) ? 0 : -1;
            };
            device_.delay_us = [](uint32_t us, void*) { delayMicroseconds(us); };
            bmi2_sens_config cfg{};
            cfg.type = BMI2_ACCEL;
            cfg.cfg.acc.bwp = BMI2_ACC_OSR2_AVG2;
            cfg.cfg.acc.odr = BMI2_ACC_ODR_25HZ;
            cfg.cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;
            cfg.cfg.acc.range = BMI2_ACC_RANGE_4G;
            if (bmi270_init(&device_) != BMI2_OK ||
                bmi2_set_sensor_config(&cfg, 1, &device_) != BMI2_OK) return false;
            configured_ = true;
        }

        // Discard any unread conversion from the previous visit.
        bmi2_sens_data discard{};
        return bmi2_sensor_enable(&accel, 1, &device_) == BMI2_OK &&
               bmi2_get_sensor_data(&discard, &device_) == BMI2_OK;
    }

    wolfy::Sample read(float& x, float& y, float& z) {
        uint8_t status;
        if (bmi2_get_status(&status, &device_) != BMI2_OK) return wolfy::Sample::Error;
        if (!(status & BMI2_DRDY_ACC_MASK)) return wolfy::Sample::Pending;
        bmi2_sens_data data{};
        if (bmi2_get_sensor_data(&data, &device_) != BMI2_OK) return wolfy::Sample::Error;
        // Assume +X right, +Y up in portrait. Verify mounting with W06.
        x = -data.acc.y / 8192.0f;
        y = -data.acc.x / 8192.0f;
        z = data.acc.z / 8192.0f;
        return wolfy::Sample::Fresh;
    }

    void stop() {
        if (configured_ && bmi2_sensor_disable(&accel, 1, &device_) != BMI2_OK) {
            configured_ = false;
        }
    }

private:
    static constexpr uint8_t accel = BMI2_ACCEL;
    bmi2_dev device_{};
    bool configured_ = false;
} motion;

// Keep the transmitter disconnected until the profile and driver are verified.
struct DisabledSender {
    bool send(const char*, uint32_t, uint32_t) { return false; }
} sender;
} // namespace

void setup() {
    pinMode(LORA_CS, OUTPUT);
    digitalWrite(LORA_CS, HIGH);
    Wire.begin(SDA, SCL, 400000);
    Wire.setTimeOut(10);
    displayReady = display.begin(); // Configures both key pull-ups and LCD_BACKLIGHT.
    if (displayReady) {
        display.setRotation(1);
        frame.setColorDepth(16);
        buffered = frame.createSprite(240, 135) != nullptr;
    }
}

void loop() {
    const uint32_t now = millis();
    const auto input = controls.poll(now, registers);
    if (app.update(now, input, registers, motion, sender) && displayReady) {
        auto draw = [](auto& canvas) {
            wolfy::renderScreen(canvas, app.navigation, app.battery.display(), app.level,
                                app.remote.model(), app.remote.configured(), app.remote.status());
        };
        if (buffered) {
            draw(frame);
            frame.pushSprite(0, 0);
        } else {
            draw(display);
        }
    }

    // PI4IOE5V6408 output port. Preserve adjacent outputs and retry failed writes.
    const bool awake = app.navigation.awake();
    if (awake != backlight) {
        const uint8_t mask = 1u << LCD_BACKLIGHT.pin;
        uint8_t port;
        if (registers.read(LCD_BACKLIGHT.address, 0x05, &port, 1)) {
            port = awake ? port | mask : port & ~mask;
            backlight = registers.write(LCD_BACKLIGHT.address, 0x05, &port, 1) ? awake : -1;
        }
    }
    delay(5);
}
