#pragma once

#include <cmath>
#include <stdint.h>
#include "Life.h"

namespace wolfy {

enum class Pose {
    Idle, Blink, Happy, Howl, Doze, Charging, Tired, Wake, Run,
    // These are compositions of v1 sprites, outside the theme animation table.
    Shake = 16, Flip, Success, Focus, Win, Paint, Miss, Meteor, Night
};

class Companion {
public:
    void enter(uint32_t now, bool waking = false) {
        leave();
        active_ = true;
        since_ = now;
        pose_ = waking ? Pose::Wake : pending_;
        rare_ = !waking && pendingRare_;
        clearPending();
    }

    void clearPending() { pending_ = Pose::Idle; pendingRare_ = false; }

    void leave() {
        active_ = light_ = beep_ = rare_ = false;
        armed_ = twisted_ = moved_ = false;
        accelLost();
        pose_ = Pose::Idle;
        frame_ = 0;
    }

    Life& life() { return life_; }
    const Life& life() const { return life_; }

    // Tool outcomes are silent. While away, keep the most recent reaction
    // for the next visible mascot. A wake gesture always takes priority.
    void event(uint32_t now, LifeEvent outcome) {
        if (outcome < LifeEvent::Tool || outcome > LifeEvent::Miss) return;
        constexpr Pose reactions[]{Pose::Success, Pose::Focus, Pose::Win, Pose::Paint, Pose::Miss};
        const auto pose = reactions[int(outcome) - int(LifeEvent::Tool)];
        const bool rare = life_.record(now, outcome);
        if (!active_) {
            pending_ = pose;
            pendingRare_ = pendingRare_ || rare;
            return;
        }
        rare_ = rare;
        since_ = now;
        pose_ = pose;
        frame_ = 0;
        light_ = beep_ = false;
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
        } else if (rare_ && age >= 1200 && age < 2400) {
            pose_ = Pose::Meteor;
            frame_ = (age - 1200) / 150 % 4;
        } else if (pose_ == Pose::Wake && age < 600) {
            frame_ = age / 150;
        } else if (charging) {
            pose_ = Pose::Charging;
            frame_ = age / 250 % 4;
        } else if (percent >= 0 && percent <= 15) {
            pose_ = Pose::Tired;
            frame_ = age / 500 % 4;
        } else if (age >= 18000) {
            pose_ = Pose::Night;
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

    bool pet(uint32_t now) { return react(now, Pose::Happy, LifeEvent::Pet); }
    bool howl(uint32_t now) { return react(now, Pose::Howl, LifeEvent::Howl); }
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
        if (!react(now, Pose::Run, LifeEvent::Twist)) return false;
        twisted_ = true;
        lastTwist_ = now;
        return true;
    }

    void accelLost() {
        resting_ = peak_ = faceUp_ = turning_ = false;
    }

    // Fresh 25 Hz samples, in g, only in the companion view. A shake
    // needs two distinct peaks separated by rest. A flip needs two
    // consecutive face-down readings after a face-up start.
    bool acceleration(uint32_t now, float x, float y, float z) {
        if (!active_ || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
            std::fabs(x) > 4 || std::fabs(y) > 4 || std::fabs(z) > 4 ||
            (moved_ && now - lastMove_ < 1800)) {
            accelLost();
            return false;
        }
        if (now - sampleAt_ >= 120) accelLost();
        sampleAt_ = now;
        const float squared = x * x + y * y + z * z;
        const bool steady = squared >= 0.64f && squared <= 1.44f;
        const bool down = steady && z < -0.8f;
        if (faceUp_ && now - upAt_ > 1200) faceUp_ = false;
        if (peak_ && now - peakAt_ > 500) peak_ = false;

        const bool flip = faceUp_ && down && turning_;
        const bool impulse = resting_ && squared > 3.24f;
        if (flip || (impulse && peak_)) {
            accelLost();
            if (!(flip ? react(now, Pose::Flip, LifeEvent::Flip)
                       : react(now, Pose::Shake, LifeEvent::Shake))) return false;
            lastMove_ = now;
            moved_ = true;
            return true;
        }
        if (steady && z > 0.8f) {
            faceUp_ = true;
            upAt_ = now;
        }
        turning_ = down;
        if (impulse) {
            peak_ = true;
            peakAt_ = now;
        }
        resting_ = steady;
        return false;
    }

private:
    bool reaction() const {
        return pose_ == Pose::Happy || pose_ == Pose::Howl || pose_ == Pose::Run ||
               (pose_ >= Pose::Shake && pose_ <= Pose::Miss);
    }

    bool react(uint32_t now, Pose pose, LifeEvent event) {
        if (!active_ || (reaction() && now - since_ < 350)) return false;
        since_ = now;
        pose_ = pose;
        frame_ = 0;
        rare_ = life_.record(now, event);
        light_ = true;
        beep_ = sound_;
        return true;
    }

    Life life_;
    Pose pending_ = Pose::Idle;
    bool pendingRare_ = false;
    bool rare_ = false;
    bool resting_ = false;
    bool peak_ = false;
    bool faceUp_ = false;
    bool turning_ = false;
    bool moved_ = false;
    uint32_t lastMove_ = 0;
    uint32_t sampleAt_ = 0;
    uint32_t upAt_ = 0;
    uint32_t peakAt_ = 0;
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
