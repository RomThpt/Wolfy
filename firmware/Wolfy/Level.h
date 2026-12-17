#pragma once

#include <cmath>

namespace wolfy {

enum class LevelStatus { Unavailable, Moving, Stable };

class Level {
public:
    // Feed fresh samples in g at a regular cadence (20–50 Hz).
    // X points right, Y down the screen, Z out of the face-up display.
    void update(float x, float y, float z) {
        const float magnitudeSquared = x * x + y * y + z * z;
        if (!std::isfinite(magnitudeSquared) || magnitudeSquared == 0) {
            unavailable();
            return;
        }

        // A face-up, stationary board should measure about 1 g.
        status_ = LevelStatus::Moving;
        if (z < 0 || magnitudeSquared < 0.9f * 0.9f || magnitudeSquared > 1.1f * 1.1f) {
            count_ = 0;
            return;
        }

        // Check all three components against a fixed anchor. Comparing only
        // adjacent samples could let a gradual tilt pass as stationary.
        if (count_ == 0 || std::fabs(x - anchor_.x) > toleranceG ||
            std::fabs(y - anchor_.y) > toleranceG || std::fabs(z - anchor_.z) > toleranceG) {
            anchor_ = {x, y, z};
            average_ = anchor_;
            count_ = 1;
            return;
        }

        // Average the initial samples, then keep smoothing with weight 1/8.
        if (count_ < stableSamples) {
            ++count_;
        }
        average_.x += (x - average_.x) / count_;
        average_.y += (y - average_.y) / count_;
        average_.z += (z - average_.z) / count_;
        if (count_ == stableSamples) {
            const auto [ax, ay, az] = average_;
            x_ = std::atan2(ax, std::sqrt(ay * ay + az * az)) * degreesPerRadian;
            y_ = std::atan2(ay, std::sqrt(ax * ax + az * az)) * degreesPerRadian;
            status_ = LevelStatus::Stable;
        }
    }

    void unavailable() {
        count_ = 0;
        status_ = LevelStatus::Unavailable;
    }

    bool zero() {
        if (status_ != LevelStatus::Stable) {
            return false;
        }
        referenceX_ = x_;
        referenceY_ = y_;
        relative_ = true;
        return true;
    }

    void reset() {
        referenceX_ = referenceY_ = 0;
        relative_ = false;
    }

    void exit() {
        reset();
        unavailable();
    }

    LevelStatus status() const { return status_; }
    bool relative() const { return relative_; }
    float xDegrees() const { return status_ == LevelStatus::Stable ? x_ - referenceX_ : NAN; }
    float yDegrees() const { return status_ == LevelStatus::Stable ? y_ - referenceY_ : NAN; }

    bool centered() const {
        return status_ == LevelStatus::Stable &&
               std::fabs(xDegrees()) <= 1.0f && std::fabs(yDegrees()) <= 1.0f;
    }

private:
    // Prototype tuning values, pending bench measurements of IMU noise.
    static constexpr int stableSamples = 8;
    static constexpr float toleranceG = 0.012f;
    static constexpr float degreesPerRadian = 57.2957795f;

    struct Sample { float x, y, z; };
    Sample anchor_{};
    Sample average_{};
    int count_ = 0;
    LevelStatus status_ = LevelStatus::Unavailable;
    float x_ = 0;
    float y_ = 0;
    float referenceX_ = 0;
    float referenceY_ = 0;
    bool relative_ = false;
};

} // namespace wolfy
