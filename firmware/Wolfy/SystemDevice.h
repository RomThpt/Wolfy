#pragma once

#include <Arduino.h>
#include <driver/temperature_sensor.h>
#include <esp_timer.h>
#include <time.h>
#include <sys/time.h>
#include "SystemApp.h"

namespace wolfy {

struct SystemDevice {
    int utcMinutes() const {
        const auto now = time(nullptr);
        struct tm utc{};
        return gmtime_r(&now, &utc) && utc.tm_year >= 120 ? utc.tm_hour * 60 + utc.tm_min : -1;
    }

    bool setUtcMinutes(int minutes) {
        if (minutes < 0 || minutes >= 1440) return false;
        const time_t now = time(nullptr);
        // System displays time of day only. Retain the UTC day when known.
        constexpr time_t firstDay = 1577836800; // 2020-01-01 UTC
        const time_t day = now < firstDay ? firstDay : now - now % 86400;
        const timeval value{day + minutes * 60, 0};
        return settimeofday(&value, nullptr) == 0;
    }

    SystemReading read() {
        SystemReading reading;
        reading.freeHeap = ESP.getFreeHeap();
        reading.flashBytes = ESP.getFlashChipSize();
        reading.uptimeSeconds = esp_timer_get_time() / 1000000;
        reading.utcMinutes = utcMinutes();

        // A one-shot reading avoids leaving the die sensor enabled off-screen.
        temperature_sensor_handle_t sensor = nullptr;
        const temperature_sensor_config_t config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(10, 70);
        if (temperature_sensor_install(&config, &sensor) == ESP_OK) {
            if (temperature_sensor_enable(sensor) == ESP_OK) {
                float value;
                if (temperature_sensor_get_celsius(sensor, &value) == ESP_OK) reading.chipC = value;
                temperature_sensor_disable(sensor);
            }
            temperature_sensor_uninstall(sensor);
        }
        return reading;
    }
};

} // namespace wolfy
