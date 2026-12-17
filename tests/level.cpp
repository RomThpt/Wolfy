#include "Level.h"

#include <cassert>
#include <cmath>

using wolfy::Level;
using wolfy::LevelStatus;

static void settle(Level& level, float x, float y, float z) {
    for (int i = 0; i < 8; ++i) {
        level.update(x, y, z);
    }
    assert(level.status() == LevelStatus::Stable);
}

static void checkAngles(const Level& level, float x, float y) {
    assert(std::fabs(level.xDegrees() - x) < 0.001f);
    assert(std::fabs(level.yDegrees() - y) < 0.001f);
}

static void checkRejected(Level& level, LevelStatus status) {
    assert(level.status() == status);
    assert(!level.zero());
    assert(!level.centered());
    assert(std::isnan(level.xDegrees()) && std::isnan(level.yDegrees()));
}

static void calibration() {
    Level level;
    checkRejected(level, LevelStatus::Unavailable);
    settle(level, 0, 0, 1);
    checkAngles(level, 0, 0);
    assert(level.centered() && !level.relative());
    assert(level.zero() && level.relative());

    const float z = std::sqrt(0.75f);
    settle(level, 0.5f, 0, z);
    checkAngles(level, 30, 0);
    settle(level, 0, -0.5f, z);
    checkAngles(level, 0, -30);
    settle(level, 0, 0, 1);
    assert(level.centered());

    settle(level, -0.5f, 0.5f, std::sqrt(0.5f));
    checkAngles(level, -30, 30);
    assert(level.zero() && level.zero());
    assert(level.centered());
    settle(level, 0, 0, 1);
    checkAngles(level, 30, -30);
    settle(level, -0.5f, 0.5f, std::sqrt(0.5f));
    assert(level.centered());
    level.reset();
    level.reset();
    assert(!level.relative() && !level.centered());
    checkAngles(level, -30, 30);

    assert(level.zero());
    level.exit();
    assert(!level.relative());
    checkRejected(level, LevelStatus::Unavailable);
    settle(level, -0.5f, 0.5f, std::sqrt(0.5f));
    checkAngles(level, -30, 30);
}

static void centerThreshold() {
    // At 1 g each component equals the sine of its axis inclination.
    const float boundary = 0.0174524064f; // sin(1 degree)
    const float outside = 0.017626408f;   // sin(1.01 degrees)
    Level level;
    settle(level, boundary, -boundary, std::sqrt(1 - 2 * boundary * boundary));
    checkAngles(level, 1, -1);
    assert(level.centered());
    settle(level, -outside, 0, std::sqrt(1 - outside * outside));
    assert(!level.centered());
    settle(level, 0, outside, std::sqrt(1 - outside * outside));
    assert(!level.centered());
}

static void motionAndRecovery() {
    Level level;
    for (int i = 0; i < 7; ++i) {
        level.update(0, 0, 1);
        checkRejected(level, LevelStatus::Moving);
    }
    level.update(0, 0, 1);
    assert(level.zero());

    for (int i = 1; i <= 20; ++i) {
        const float x = 0.008f * i;
        level.update(x, 0, std::sqrt(1 - x * x));
        if (i >= 2) {
            checkRejected(level, LevelStatus::Moving);
        }
    }
    level.update(0, 0, 1.5f);
    checkRejected(level, LevelStatus::Moving);
    level.update(0, 0, -1);
    checkRejected(level, LevelStatus::Moving);
    for (int i = 0; i < 20; ++i) {
        level.update(i % 2 ? 0.002f : -0.002f, 0, 1);
    }
    assert(level.centered() && level.relative());

    settle(level, 0, 0.5f, std::sqrt(0.75f));
    assert(level.zero());
    level.update(0, 0, 0);
    checkRejected(level, LevelStatus::Unavailable);
    level.update(NAN, 0, 1);
    checkRejected(level, LevelStatus::Unavailable);
    level.update(0, INFINITY, 1);
    checkRejected(level, LevelStatus::Unavailable);
    level.update(0, 0, 1);
    checkRejected(level, LevelStatus::Moving);
    settle(level, 0, 0, 1);
    assert(level.relative());
    checkAngles(level, 0, -30);
    level.unavailable();
    checkRejected(level, LevelStatus::Unavailable);
}

int main() {
    calibration();
    centerThreshold();
    motionAndRecovery();
}
