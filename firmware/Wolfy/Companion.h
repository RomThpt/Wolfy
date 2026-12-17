#pragma once

#include <cmath>
#include <stdint.h>

namespace wolfy {

enum class Pose { Idle, Blink, Happy, Howl, Doze, Charging, Tired, Wake, Run };

class Companion {
public:
    void enter(uint32_t now, bool waking = false) {
        leave();
        active_ = true;
        since_ = now;
        pose_ = waking ? Pose::Wake : Pose::Idle;
    }

    void leave() {
        const bool enabled = sound_;
        *this = Companion{};
        sound_ = enabled;
    }

    void setSound(bool enabled) {
        sound_ = enabled;
        if (!enabled) beep_ = false;
    }

    bool sound() const { return sound_; }
    bool beep() const { return beep_; }
    bool light() const { return light_; }
    Pose pose() const { return pose_; }
    uint8_t frame() const { return frame_; }

    // Unknown charge is -1. Only a positive charging indication overrides low charge.
    void update(uint32_t now, int percent, bool charging) {
        if (!active_) return;
        const uint32_t age = now - since_;
        if (age >= 80) beep_ = false;
        if (age >= 180) light_ = false;

        if (reaction() && age < 1200) {
            frame_ = age / 100 % 4;
        } else if (pose_ == Pose::Wake && age < 600) {
            frame_ = age / 150;
        } else if (charging) {
            pose_ = Pose::Charging;
            frame_ = age / 250 % 4;
        } else if (percent >= 0 && percent <= 15) {
            pose_ = Pose::Tired;
            frame_ = age / 500 % 4;
        } else if (age >= 12000) {
            pose_ = Pose::Doze;
            frame_ = age / 500 % 4;
        } else if (age % 3200 >= 3080) {
            pose_ = Pose::Blink;
            frame_ = (age % 3200 - 3080) / 30;
        } else {
            pose_ = Pose::Idle;
            frame_ = age / 250 % 4;
        }
    }

    bool pet(uint32_t now) { return react(now, Pose::Happy); }
    bool howl(uint32_t now) { return react(now, Pose::Howl); }
    void gyroLost() { armed_ = false; }

    // Supply only fresh gyroscope samples from the companion view. Require
    // a quiet sample before each twist, including after entry or sensor loss.
    bool twist(uint32_t now, float zDegreesPerSecond) {
        if (!active_ || !std::isfinite(zDegreesPerSecond)) {
            gyroLost();
            return false;
        }
        const float speed = std::fabs(zDegreesPerSecond);
        if (speed < 45) {
            armed_ = true;
            quietAt_ = now;
        }
        if (!armed_ || speed < 180) return false;
        armed_ = false;
        if (now - quietAt_ > 250 || (twisted_ && now - lastTwist_ < 1800)) return false;
        if (!react(now, Pose::Run)) return false;
        twisted_ = true;
        lastTwist_ = now;
        return true;
    }

private:
    bool reaction() const {
        return pose_ == Pose::Happy || pose_ == Pose::Howl || pose_ == Pose::Run;
    }

    bool react(uint32_t now, Pose pose) {
        if (!active_ || (reaction() && now - since_ < 350)) return false;
        since_ = now;
        pose_ = pose;
        frame_ = 0;
        light_ = true;
        beep_ = sound_;
        return true;
    }

    Pose pose_ = Pose::Idle;
    uint8_t frame_ = 0;
    uint32_t since_ = 0;
    uint32_t lastTwist_ = 0;
    uint32_t quietAt_ = 0;
    bool active_ = false;
    bool sound_ = false;
    bool beep_ = false;
    bool light_ = false;
    bool twisted_ = false;
    bool armed_ = false;
};

} // namespace wolfy
