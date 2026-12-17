#pragma once

#include <Arduino_Nesso_N1.h>
#include <driver/gpio.h>
#include <esp_adc/adc_oneshot.h>
#include <optional>
#include "Board.h"

namespace wolfy {

class PortDevice : public Registers<TwoWire> {
public:
    PortDevice() : Registers<TwoWire>(Wire) {}

    uint8_t probe(uint8_t address) {
        Wire.beginTransmission(address);
        return Wire.endTransmission(true);
    }

    std::optional<int> grove() {
        // No pulls or changes to GROVE_POWER_EN.
        gpio_config_t config{};
        config.pin_bit_mask = (1ULL << GROVE_IO_0) | (1ULL << GROVE_IO_1);
        config.mode = GPIO_MODE_INPUT;
        if (gpio_config(&config) != ESP_OK) return {};
        return gpio_get_level(gpio_num_t(GROVE_IO_0)) |
               (gpio_get_level(gpio_num_t(GROVE_IO_1)) << 1);
    }

    struct Hat {
        std::optional<int> d2, d3;
    };

    Hat hat() {
        // analogRead also returns zero on failure. Use the checked one-shot
        // driver to distinguish a grounded input from a failed conversion.
        adc_oneshot_unit_init_cfg_t config{};
        config.unit_id = ADC_UNIT_1;
        adc_oneshot_unit_handle_t unit;
        if (adc_oneshot_new_unit(&config, &unit) != ESP_OK) return {};
        const Hat result{sample(unit, D2), sample(unit, D3)};
        adc_oneshot_del_unit(unit);
        return result;
    }

    bool send(const char* line, int size) {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        if (!started_) {
            Serial.begin();
            Serial.setTxTimeoutMs(0);
            started_ = true;
        }
        return Serial && Serial.availableForWrite() >= size &&
               Serial.write(line, size) == size_t(size);
#else
        // Never fall back to UART when the user has disabled USB CDC.
        return false;
#endif
    }

private:
    bool started_ = false;

    static std::optional<int> sample(adc_oneshot_unit_handle_t unit, int pin) {
        adc_unit_t id;
        adc_channel_t channel;
        adc_oneshot_chan_cfg_t config{};
        config.bitwidth = ADC_BITWIDTH_12;
        config.atten = ADC_ATTEN_DB_12;
        int value;
        if (adc_oneshot_io_to_channel(pin, &id, &channel) != ESP_OK || id != ADC_UNIT_1 ||
            adc_oneshot_config_channel(unit, channel, &config) != ESP_OK ||
            adc_oneshot_read(unit, channel, &value) != ESP_OK) return {};
        return value;
    }
};

} // namespace wolfy
