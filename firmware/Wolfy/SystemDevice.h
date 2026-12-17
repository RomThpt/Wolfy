#pragma once

#include <Arduino.h>
#include <driver/temperature_sensor.h>
#include <esp_timer.h>
#include <time.h>
#include "SystemApp.h"

namespace wolfy {

struct SystemDevice {
    SystemReading read() {
        SystemReading reading;
        reading.freeHeap = ESP.getFreeHeap();
        reading.flashBytes = ESP.getFlashChipSize();
        reading.uptimeSeconds = esp_timer_get_time() / 1000000;
        const auto now = time(nullptr);
        struct tm utc{};
        if (gmtime_r(&now, &utc) && utc.tm_year >= 120)
            reading.utcMinutes = utc.tm_hour * 60 + utc.tm_min;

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
