#pragma once

#include <Arduino.h>
#include <bootloader_random.h>
#include <esp_event.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <esp_wifi_default.h>
#include <cstring>

namespace wolfy {

// One local AP at a time. Stop on every exit, including a partial start.
// Leave shared TCP/IP and event loop infrastructure available between visits.
class LocalAP {
public:
    const char* password() const { return password_; }
    bool active() const { return started_ && esp_netif_is_netif_up(net_); }

    bool start(const char* ssid) {
        wifi_config_t config{};
        const size_t length = std::strlen(ssid);
        if (net_ || !length || length >= sizeof(config.ap.ssid)) return false;
        if (esp_netif_init() != ESP_OK) return false;
        const auto loop = esp_event_loop_create_default();
        if (loop != ESP_OK && loop != ESP_ERR_INVALID_STATE) return false;

        // Generate the key with RF off, outside the Ports one-shot ADC reads.
        constexpr char alphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
        static_assert(sizeof(alphabet) == 33);
        uint8_t bytes[12];
        bootloader_random_enable();
        esp_fill_random(bytes, sizeof(bytes));
        bootloader_random_disable();
        for (size_t i = 0; i < sizeof(bytes); ++i) password_[i] = alphabet[bytes[i] & 31];

        // Configure WPA2 in RAM before the first beacon. No station mode.
        std::memcpy(config.ap.ssid, ssid, length);
        std::memcpy(config.ap.password, password_, sizeof(password_));
        config.ap.authmode = WIFI_AUTH_WPA2_PSK;
        config.ap.max_connection = 1;
        config.ap.channel = 1;
        const esp_netif_config_t ap = ESP_NETIF_DEFAULT_WIFI_AP();
        net_ = esp_netif_new(&ap);
        if (!net_ || esp_netif_attach_wifi_ap(net_) != ESP_OK ||
            esp_wifi_set_default_wifi_ap_handlers() != ESP_OK) return false;
        wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
        init.nvs_enable = false;
        initialized_ = esp_wifi_init(&init) == ESP_OK;
        if (!initialized_ || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
            esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK ||
            esp_wifi_set_config(WIFI_IF_AP, &config) != ESP_OK ||
            esp_wifi_start() != ESP_OK) return false;
        started_ = true;
        const uint32_t since = millis();
        while (!active() && millis() - since < 1000) delay(5);
        return active();
    }

    bool stop() {
        std::memset(password_, 0, sizeof(password_));
        if (started_ && esp_wifi_stop() != ESP_OK) return false;
        started_ = false;
        if (initialized_ && esp_wifi_deinit() != ESP_OK) return false;
        initialized_ = false;
        if (net_) esp_netif_destroy_default_wifi(net_);
        net_ = nullptr;
        return true;
    }

private:
    esp_netif_t* net_ = nullptr;
    bool initialized_ = false;
    bool started_ = false;
    char password_[13]{};
};

} // namespace wolfy
