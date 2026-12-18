#pragma once

#include <cstring>
#include <mutex>
#include <Preferences.h>
#include <esp_timer.h>
#include "RadioPolicy.h"

namespace wolfy {

class RadioSettings {
public:
    struct State {
        RadioConfig config;
        uint32_t used;
        bool antenna, tx, available;
    };

    void begin() {
        Preferences prefs;
        if (!prefs.begin(space, false)) return;
        if (prefs.isKey(configKey)) {
            RadioConfig saved;
            if (prefs.getBytes(configKey, &saved, sizeof saved) != sizeof saved || !saved.valid()) return;
            config_ = saved;
        }
        available_ = airtime_.load(prefs);
    }

    State state() const {
        const std::lock_guard lock(mutex_);
        return {config_, airtime_.used(now()), consent_.antenna(), permitted(), available_};
    }

    bool configure(RadioConfig config) {
        const std::lock_guard lock(mutex_);
        consent_ = {};
        if (!available_ || !config.valid()) return false;
        Preferences prefs;
        RadioConfig saved;
        if (!prefs.begin(space, false) || prefs.putBytes(configKey, &config, sizeof config) != sizeof config ||
            prefs.getBytes(configKey, &saved, sizeof saved) != sizeof saved ||
            std::memcmp(&saved, &config, sizeof saved)) return fault();
        config_ = config;
        return true;
    }

    void confirmAntenna() {
        const std::lock_guard lock(mutex_);
        consent_.confirm(config_.france && available_);
    }

    void toggleTransmit() {
        const std::lock_guard lock(mutex_);
        if (available_) consent_.arm();
    }

    bool permits() const {
        const std::lock_guard lock(mutex_);
        return permitted();
    }

    bool reserve(uint32_t airtimeMs) {
        const std::lock_guard lock(mutex_);
        if (!permitted() || !airtimeMs || airtimeMs > RadioAirtime::limit - airtime_.used(now())) return false;
        Preferences prefs;
        if (!prefs.begin(space, false) || !airtime_.reserve(prefs, now(), airtimeMs)) return fault();
        return true;
    }

private:
    static uint64_t now() { return uint64_t(esp_timer_get_time()) / 1000; }
    bool permitted() const { return available_ && config_.france && consent_.armed(); }
    bool fault() {
        available_ = false;
        consent_ = {};
        return false;
    }

    static constexpr auto space = "wolfy-radio";
    static constexpr auto configKey = "settings1";
    mutable std::mutex mutex_;
    RadioConfig config_;
    RadioConsent consent_;
    RadioAirtime airtime_;
    bool available_ = false;
};

inline RadioSettings radioSettings;

} // namespace wolfy
