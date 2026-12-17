#pragma once

#include <Arduino_Nesso_N1.h>
#include <SPI.h>
#include <atomic>
#include <initializer_list>
#include <esp_ieee802154.h>
#include "Board.h"
#include "Radios.h"

namespace wolfy {

class RadioDevice {
public:
    bool start(RadioMode mode) {
        if (mode == RadioMode::LoRa) return startLoRa();
        if (mode != RadioMode::Ieee) return false;

        // Only request energy detection. Never start the frame receiver.
        esp_ieee802154_event_cb_list_t events{};
        events.ed_done_cb = energyDone;
        registered_ = esp_ieee802154_event_callback_list_register(events) == ESP_OK;
        if (!registered_) return false;
        // Even a partial MAC init may have powered up the RF front end.
        ieee_ = true;
        return esp_ieee802154_enable() == ESP_OK &&
               esp_ieee802154_set_rx_when_idle(false) == ESP_OK &&
               esp_ieee802154_set_channel(15) == ESP_OK;
    }

    bool read(int& dbm) {
        if (lora_) {
            // GetRssiInst, valid only in RX. Do not access the packet buffer.
            return command({0x15, 0, 0}, &dbm);
        }
        energy_ = pending;
        if (!ieee_ || esp_ieee802154_energy_detect(64) != ESP_OK) return false;
        // 64 symbols at 16 us each. Bound the wait for a missing ISR.
        const uint32_t since = millis();
        while (energy_ == pending && millis() - since < 20) delay(1);
        dbm = energy_;
        return dbm != pending;
    }

    bool stop() {
        if (lora_) {
            // Hold reset low and turn off the LNA and antenna switch.
            if (!setPins(0x05, false)) return false;
            lora_ = false;
        }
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
    // The Nesso N1 uses PI4IOE5V6408 P5 (LNA), P6 (switch) and P7 (reset).
    static bool setPins(uint8_t reg, bool high) {
        Registers<TwoWire> io(Wire);
        uint8_t value;
        if (!io.read(0x43, reg, &value, 1)) return false;
        value = high ? value | 0xe0 : value & ~0xe0;
        return io.write(0x43, reg, &value, 1);
    }

    bool startLoRa() {
        if (!SPI.bus()) return false;
        pinMode(LORA_BUSY, INPUT);
        lora_ = true;
        // Set output latches to low before enabling the three drivers.
        if (!setPins(0x05, false) || !setPins(0x03, true) || !setPins(0x07, false))
            return false;
        delay(1);
        if (!setPins(0x05, true)) return false;
        delay(5);

        // SX1262 operating commands. Frequency word = 868 MHz * 2^25 / 32 MHz.
        if (!command({0x80, 0}) ||                  // Standby RC
            !command({0x97, 0, 0, 1, 0x40}) ||     // DIO3 TCXO, 1.6 V, 5 ms
            !command({0x89, 0x7f}) ||               // Calibrate after reset
            !command({0x9d, 1}) ||                  // DIO2 controls RF switch
            !command({0x8a, 1}) ||                  // LoRa
            !command({0x98, 0xd7, 0xdb}) ||         // 863-870 MHz image calibration
            !command({0x86, 0x36, 0x40, 0, 0}) ||
            !command({0x8b, 9, 4, 3, 0}) ||        // SF9, 125 kHz, 4/7
            !command({0x82, 0xff, 0xff, 0xff}))    // Continuous RX
            return false;
        delay(10);
        return true;
    }

    static bool command(std::initializer_list<uint8_t> bytes, int* dbm = nullptr) {
        const uint32_t since = millis();
        while (digitalRead(LORA_BUSY)) {
            if (millis() - since >= 50) return false;
            delay(1);
        }
        // M5GFX owns SPI2_HOST. Share its Arduino SPI lock, never begin/end the bus.
        uint8_t response[5];
        if (bytes.size() < (dbm ? 3u : 2u) || bytes.size() > sizeof(response)) return false;
        SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
        digitalWrite(LORA_CS, LOW);
        // The ESP32 bulk transfer reads whole words, even for short commands.
        size_t i = 0;
        for (auto byte : bytes) response[i++] = SPI.transfer(byte);
        digitalWrite(LORA_CS, HIGH);
        SPI.endTransaction();
        delayMicroseconds(2); // Allow BUSY to assert after NSS rises.
        const int status = (response[1] >> 1) & 7;
        if (!response[1] || response[1] == 0xff || (status >= 3 && status <= 5)) return false;
        if (dbm) {
            if ((response[1] & 0x70) != 0x50) return false;
            *dbm = -(response[2] + 1) / 2;
        }
        return true;
    }

    static constexpr int pending = 256;
    static inline std::atomic<int> energy_{pending};
    static void IRAM_ATTR energyDone(int8_t power) { energy_ = power; }

    bool lora_ = false;
    bool ieee_ = false;
    bool registered_ = false;
};

} // namespace wolfy
