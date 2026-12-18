#pragma once

#include <Arduino.h>
#include <bootloader_random.h>
#include <esp_random.h>
#include <nvs.h>
#include "PairStore.h"

namespace wolfy {

class PairDevice {
    class Store {
    public:
        explicit Store(const char* name) : ready(nvs_open(name, NVS_READWRITE, &handle_) == ESP_OK) {}
        ~Store() { if (ready) nvs_close(handle_); }

        PairRead read(const char* name, void* value, size_t size) const {
            size_t length = size;
            const auto result = nvs_get_blob(handle_, name, value, &length);
            if (result == ESP_ERR_NVS_NOT_FOUND) return PairRead::Missing;
            return result == ESP_OK && length == size ? PairRead::Present : PairRead::Invalid;
        }

        bool erase(const char* name) const {
            const auto result = nvs_erase_key(handle_, name);
            return result == ESP_ERR_NVS_NOT_FOUND || (result == ESP_OK && nvs_commit(handle_) == ESP_OK);
        }

        bool write(const char* name, const void* value, size_t size) const {
            return nvs_set_blob(handle_, name, value, size) == ESP_OK && nvs_commit(handle_) == ESP_OK;
        }

    private:
        nvs_handle_t handle_{};

    public:
        const bool ready;
    };

public:
    bool start() {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        Serial.begin(115200);
        Serial.setTxTimeoutMs(0);
        for (int n = Serial.available(); n > 0; --n) Serial.read();
        PairSerial::Challenge challenge;
        bootloader_random_enable();
        esp_fill_random(challenge, sizeof challenge);
        bootloader_random_disable();
        serial_.start(challenge);
        return true;
#else
        return false;
#endif
    }

    PairState poll() {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        return serial_.poll(Serial);
#else
        return PairState::Failed;
#endif
    }

    PairRole role() const { return serial_.role(); }

    bool confirm() {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        return serial_.confirm(Serial);
#else
        return false;
#endif
    }

    bool install() {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        if (!serial_.approved()) return false;
        Store chat("wolfy-chat"), mesh("wolfy-mesh");
        const bool ok = chat.ready && mesh.ready && PairStore::install(chat, mesh, serial_.config());
        serial_.finish(Serial, ok);
        return ok;
#else
        return false;
#endif
    }

    static bool remove() {
        Store chat("wolfy-chat"), mesh("wolfy-mesh");
        return chat.ready && mesh.ready && PairStore::remove(chat, mesh);
    }

    void cancel() {
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
        serial_.cancel(Serial);
#endif
    }

private:
    PairSerial serial_;
};

} // namespace wolfy
