#pragma once

#include <Arduino_Nesso_N1.h>
#include <SPI.h>
#include <atomic>
#include <esp_ieee802154.h>
#include "Board.h"
#include "LoRaReceiver.h"
#include "Radios.h"

namespace wolfy {

class RadioDevice {
public:
    const char* loraError() const { return lora_.error(); }

    bool start(RadioMode mode) {
        if (mode == RadioMode::LoRa) return lora_.start();
        if (mode != RadioMode::Ieee) return false;

        // Only request energy detection. Never start the frame receiver.
        esp_ieee802154_event_cb_list_t events{};
        events.ed_done_cb = energyDone;
        registered_ = esp_ieee802154_event_callback_list_register(events) == ESP_OK;
        if (!registered_) return false;
        // Even a partial MAC init may have powered up the RF front end.
        ieee_ = true;
        return esp_ieee802154_enable() == ESP_OK &&
               esp_ieee802154_set_rx_when_idle(false) == ESP_OK;
    }

    bool setChannel(int channel) {
        return ieee_ && channel >= Radios::firstChannel && channel <= Radios::lastChannel &&
               esp_ieee802154_set_channel(channel) == ESP_OK;
    }

    bool read(int& dbm) {
        if (lora_.active()) return lora_.read(dbm);
        energy_ = pending;
        if (!ieee_ || esp_ieee802154_energy_detect(64) != ESP_OK) return false;
        // 64 symbols at 16 us each. Bound the wait for a missing ISR.
        const uint32_t since = millis();
        while (energy_ == pending && millis() - since < 20) delay(1);
        dbm = energy_;
        return dbm != pending;
    }

    bool stop() {
        if (!lora_.stop()) return false;
        if (ieee_) {
            if (esp_ieee802154_sleep() != ESP_OK) return false;
            const auto result = esp_ieee802154_disable();
            // ESP-IDF 5.5.5 releases the shared modem clock and marks the
            // radio disabled even on MAC deinit failure. Never disable twice.
            ieee_ = false;
            if (result != ESP_OK) return false;
        }
        if (registered_) {
            if (esp_ieee802154_event_callback_list_unregister() != ESP_OK) return false;
            registered_ = false;
        }
        return true;
    }

private:
    struct LoRaBus {
        static bool prepare() {
            if (!SPI.bus()) return false;
            pinMode(LORA_BUSY, INPUT);
            return true;
        }

        static bool pins(uint8_t reg, uint8_t bits) {
            Registers<TwoWire> io(Wire);
            uint8_t value;
            if (!io.read(0x43, reg, &value, 1)) return false;
            value = (value & 0x1f) | bits;
            return io.write(0x43, reg, &value, 1);
        }

        static bool busy() { return digitalRead(LORA_BUSY); }
        static void waitMs(uint32_t ms) { delay(ms); }

        static void select() {
            // M5GFX owns SPI2_HOST. Share its lock, never begin/end the bus.
            SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
            digitalWrite(LORA_CS, LOW);
        }

        static uint8_t transfer(uint8_t byte) { return SPI.transfer(byte); }

        static void release() {
            digitalWrite(LORA_CS, HIGH);
            SPI.endTransaction();
            delayMicroseconds(2); // Allow BUSY to assert after NSS rises.
        }
    };

    static constexpr int pending = 256;
    static inline std::atomic<int> energy_{pending};
    static void IRAM_ATTR energyDone(int8_t power) { energy_ = power; }

    LoRaReceiver<LoRaBus> lora_;
    bool ieee_ = false;
    bool registered_ = false;
};

} // namespace wolfy
