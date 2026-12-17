#pragma once

#include <cstring>
#include "Battery.h"

namespace wolfy {

enum class NearbyMode { Off, Wifi, Ble, Beacon };

class Nearby {
public:
    static constexpr uint32_t limitMs = 120000;
    using Password = char[13];
    using BeaconName = char[13];

    NearbyMode mode() const { return mode_; }
    const char* password() const { return password_; }
    const char* beaconName() const { return name_; }
    const char* message() const { return message_; }
    bool stopping() const { return stopping_; }
    bool finding() const { return finding_; }
    uint16_t toneHz(uint32_t now) const { return finding_ && now - foundAt_ < 100 ? 1800 : 0; }

    // Poll even while hidden. Only completed actions (0 = Wi-Fi, 1 = BLE,
    // 2 = Beacon) can start sharing. A timeout or failed teardown consumes the action.
    template<class Radio>
    bool update(uint32_t now, bool visible, int pressed, const BatteryDisplay& battery,
                Radio& radio) {
        if (stopping_) return stop(radio, "Share stopped");
        if (!visible) {
            if (mode_ != NearbyMode::Off) return stop(radio, "");
            message_ = "";
            return false;
        }
        const int percent = level(battery);
        const auto request = pressed == 0 ? NearbyMode::Wifi :
                             pressed == 1 ? NearbyMode::Ble :
                             pressed == 2 ? NearbyMode::Beacon : NearbyMode::Off;
        if (mode_ != NearbyMode::Off) {
            if (now - started_ >= limitMs) return stop(radio, "Timed out");
            if (mode_ != NearbyMode::Beacon && percent < 0) return stop(radio, "No reading");
            if (request == NearbyMode::Off) {
                if (mode_ == NearbyMode::Beacon) {
                    if (!radio.advertising()) return stop(radio, "Beacon ended");
                } else if (!radio.publish(percent)) return stop(radio, "Share ended");
                if (mode_ == NearbyMode::Wifi && radio.takeFind()) {
                    finding_ = true;
                    foundAt_ = now;
                    return true;
                }
                if (finding_ && now - foundAt_ >= 1200) {
                    finding_ = false;
                    return true;
                }
                return false;
            }
            const bool toggle = request == mode_;
            stop(radio, "");
            if (toggle || stopping_) return true;
        }
        if (request == NearbyMode::Off) return false;
        if (request != NearbyMode::Beacon && percent < 0) {
            message_ = "No reading";
            return true;
        }
        started_ = now;
        message_ = "";
        mode_ = request;
        if (mode_ == NearbyMode::Beacon) {
            if (!radio.startBeacon(name_)) return stop(radio, "Start failed");
        } else if (!radio.start(mode_, percent, password_)) return stop(radio, "Start failed");
        return true;
    }

private:
    // The gauge exposes a short percent string or a dash. Never send
    // missing or malformed readings as a valid empty battery.
    static int level(const BatteryDisplay& battery) {
        int value = 0;
        const auto& text = battery.percent;
        for (size_t i = 0; i < sizeof(text) - 1; ++i) {
            if (i && text[i] == '%' && !text[i + 1] && value <= 100) return value;
            if (text[i] < '0' || text[i] > '9') break;
            value = value * 10 + text[i] - '0';
        }
        return -1;
    }

    template<class Radio>
    bool stop(Radio& radio, const char* reason) {
        finding_ = false;
        std::memset(password_, 0, sizeof(password_));
        std::memset(name_, 0, sizeof(name_));
        stopping_ = !radio.stop();
        if (!stopping_) mode_ = NearbyMode::Off;
        message_ = stopping_ ? "Stop failed" : reason;
        return true;
    }

    uint32_t started_ = 0;
    uint32_t foundAt_ = 0;
    bool finding_ = false;
    NearbyMode mode_ = NearbyMode::Off;
    Password password_{};
    BeaconName name_{};
    const char* message_ = "";
    bool stopping_ = false;
};

} // namespace wolfy
