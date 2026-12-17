#pragma once

#include <stdint.h>
#include "Pulse.h"

namespace wolfy {

enum class RadioMode { Off, LoRa, Ieee };

class Radios {
public:
    static constexpr uint32_t limitMs = 60000;
    static constexpr uint32_t sampleMs = 250;
    static constexpr int historyCapacity = 5;
    static constexpr int firstChannel = 11;
    static constexpr int lastChannel = 26;

    int channel() const { return energy_.channel; }
    bool fresh() const { return energy_.fresh; }
    const PulseStats& channelStats(int channel) const {
        return energy_.stats[channel - firstChannel];
    }

    RadioMode mode() const { return mode_; }
    const Pulse& pulse() const { return pulse_; }
    uint16_t toneHz(uint32_t now) { return pulse_.toneHz(now); }
    int dbm() const { return dbm_; }
    int threshold() const { return threshold_; }
    bool high() const { return pulse_.count() && dbm_ >= threshold_; }
    bool showPeaks() const { return showPeaks_; }
    int historyCount() const { return historyCount_; }
    int historyPage() const { return historyPage_; }
    const PulseStats* summary() const {
        return historyPage_ ? &history_[historyPage_ - 1] : nullptr;
    }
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
            historyPage_ = 0;
            if (mode_ != RadioMode::Off) return stop(device, "");
            message_ = "";
            return false;
        }
        if (mode_ != RadioMode::Off && now - started_ >= limitMs)
            return stop(device, "Timed out");

        // Selection changes never delay a due sample or extend the session.
        if (pressed == 2) {
            if (mode_ == RadioMode::Ieee) {
                const int next = channel() == lastChannel ? firstChannel : channel() + 1;
                if (!device.setChannel(next)) return stop(device, "Channel error");
                energy_.channel = next;
                energy_.fresh = false;
                dbm_ = 0;
            } else threshold_ = threshold_ == -40 ? -120 : threshold_ + 5;
        }
        if (pressed == 3) {
            if (mode_ == RadioMode::LoRa) showPeaks_ = !showPeaks_;
            else historyPage_ = (historyPage_ + 1) % (historyCount_ + 1);
        }
        if (pressed == 0 || pressed == 1) {
            historyPage_ = 0;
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
            if (mode_ == RadioMode::Ieee && !device.setChannel(channel()))
                return stop(device, "Channel error");
        } else if (mode_ == RadioMode::Off || now - sampled_ < sampleMs) {
            return pressed == 2 || pressed == 3;
        }

        sampled_ = now;
        if (!device.read(dbm_))
            return stop(device, mode_ == RadioMode::LoRa ? device.loraError() : "Read failed");
        if (mode_ == RadioMode::LoRa) pulse_.push(now, dbm_);
        else {
            energy_.stats[channel() - firstChannel].add(dbm_);
            energy_.fresh = true;
        }
        return true;
    }

private:
    template<class Device>
    bool stop(Device& device, const char* reason) {
        // Archive once, even if the device needs several shutdown attempts.
        if (pulse_.count()) {
            if (historyCount_ < historyCapacity) ++historyCount_;
            for (int i = historyCount_ - 1; i > 0; --i) history_[i] = history_[i - 1];
            history_[0] = pulse_.stats();
        }
        historyPage_ = 0;
        showPeaks_ = false;
        pulse_ = {};
        energy_ = {};
        dbm_ = 0;
        stopping_ = !device.stop();
        if (!stopping_) mode_ = RadioMode::Off;
        message_ = stopping_ ? "Stop failed" : reason;
        return true;
    }

    struct Energy {
        PulseStats stats[lastChannel - firstChannel + 1]{};
        int channel = 15;
        bool fresh = false;
    } energy_;
    Pulse pulse_;
    PulseStats history_[historyCapacity]{};
    int historyCount_ = 0;
    int historyPage_ = 0;
    int threshold_ = -80;
    bool showPeaks_ = false;
    RadioMode mode_ = RadioMode::Off;
    uint32_t started_ = 0;
    uint32_t sampled_ = 0;
    int dbm_ = 0;
    const char* message_ = "";
    bool stopping_ = false;
};

} // namespace wolfy
