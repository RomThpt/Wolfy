#pragma once

#include <stdint.h>
#include "Pulse.h"

namespace wolfy {

enum class RadioMode { Off, LoRa, Ieee };

class Radios {
public:
    static constexpr uint32_t limitMs = 60000;
    static constexpr uint32_t sampleMs = 250;

    RadioMode mode() const { return mode_; }
    const Pulse& pulse() const { return pulse_; }
    uint16_t toneHz(uint32_t now) { return pulse_.toneHz(now); }
    int dbm() const { return dbm_; }
    const char* message() const { return message_; }
    bool stopping() const { return stopping_; }

    // Poll even while hidden so a failed shutdown can be retried. Only a
    // completed action (0 = LoRa, 1 = 802.15.4) may start a measurement.
    template<class Device>
    bool update(uint32_t now, bool visible, int pressed, Device& device) {
        if (stopping_) {
            // Recover the original LoRa diagnostic once shutdown succeeds.
            const auto reason = mode_ == RadioMode::LoRa ? device.loraError() : "";
            return stop(device, *reason ? reason : "Stopped");
        }
        if (!visible) {
            if (mode_ != RadioMode::Off) return stop(device, "");
            message_ = "";
            return false;
        }
        if (mode_ != RadioMode::Off && now - started_ >= limitMs)
            return stop(device, "Timed out");

        if (pressed == 0 || pressed == 1) {
            const auto next = pressed == 0 ? RadioMode::LoRa : RadioMode::Ieee;
            if (mode_ != RadioMode::Off) {
                const bool toggle = mode_ == next;
                stop(device, "");
                if (toggle || stopping_) return true;
            }
            mode_ = next;
            message_ = "";
            started_ = now;
            if (!device.start(mode_))
                return stop(device, next == RadioMode::LoRa ? device.loraError() : "Start failed");
        } else if (mode_ == RadioMode::Off || now - sampled_ < sampleMs) {
            return false;
        }

        sampled_ = now;
        if (!device.read(dbm_))
            return stop(device, mode_ == RadioMode::LoRa ? device.loraError() : "Read failed");
        if (mode_ == RadioMode::LoRa) pulse_.push(now, dbm_);
        return true;
    }

private:
    template<class Device>
    bool stop(Device& device, const char* reason) {
        pulse_ = {};
        dbm_ = 0;
        stopping_ = !device.stop();
        if (!stopping_) mode_ = RadioMode::Off;
        message_ = stopping_ ? "Stop failed" : reason;
        return true;
    }

    Pulse pulse_;
    RadioMode mode_ = RadioMode::Off;
    uint32_t started_ = 0;
    uint32_t sampled_ = 0;
    int dbm_ = 0;
    const char* message_ = "";
    bool stopping_ = false;
};

} // namespace wolfy
