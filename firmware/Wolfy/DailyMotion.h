#pragma once

#include <cmath>
#include <cstdint>

namespace wolfy {

// A single conversion from the shared accelerometer, in the same axes as Level.
struct DailyMotionSample {
    bool fresh = false;
    float x = 0, y = 0, z = 0;

    float squared() const { return x * x + y * y + z * z; }
    bool valid() const {
        const auto g2 = squared();
        return fresh && std::isfinite(g2) && g2 > 0 && g2 <= 48; // +/-4 g per axis
    }
};

} // namespace wolfy
