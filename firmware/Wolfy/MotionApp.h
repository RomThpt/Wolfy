#pragma once

#include <cstdio>
#include "AppSDK.h"
#include "DailyMotion.h"
#include "ToolboxView.h"

namespace wolfy {

class MotionApp {
public:
    static constexpr AppDescriptor descriptor{"Motion", layout::level};

    bool active() const { return tracking_; }
    unsigned steps() const { return steps_; }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char*) {
        if (pressed == 1) {
            *this = {};
            return true;
        }
        if (pressed == 0) {
            tracking_ = !tracking_;
            available_ = armed_ = moving_ = false;
            return true;
        }
        if (!tracking_) return false;
        const DailyMotionSample& sample = devices.dailyMotion;
        const bool lost = available_ && (now - last_ >= 100 || (sample.fresh && !sample.valid()));
        if (lost) available_ = armed_ = moving_ = false;
        if (!sample.valid()) return lost;

        const bool first = !available_;
        available_ = true;
        last_ = now;
        g_ = std::sqrt(sample.squared());
        // One count per rising pulse, with hysteresis and a minimum step interval.
        if (g_ <= 1.05f) armed_ = true;
        if (g_ >= 1.18f && armed_) {
            armed_ = false;
            if ((!steps_ || now - stepAt_ >= 260) && steps_ < 999999) {
                ++steps_;
                stepAt_ = now;
            }
        }
        if (std::fabs(g_ - 1) >= 0.1f) {
            moving_ = true;
            movedAt_ = now;
        } else if (now - movedAt_ >= 500) {
            moving_ = false;
        }
        if (!first && now - painted_ < 100) return false;
        painted_ = now;
        return true;
    }

    template<class Devices>
    void leave(Devices&) { *this = {}; }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        char count[12], force[16] = "-";
        std::snprintf(count, sizeof count, "%u", steps_);
        if (available_) std::snprintf(force, sizeof force, "%.2f g", double(g_));
        const char* status = !tracking_ ? "Stopped" : !available_ ? "No IMU" :
                             moving_ ? "Moving" : "Still";
        ui::label(c, {4, 35, 162, 20}, "Est. steps", 1.5f, ui::muted);
        ui::label(c, {4, 55, 162, 32}, count, 3);
        ui::label(c, {4, 87, 162, 22}, status, 2, ui::amber);
        ui::label(c, {4, 109, 162, 22}, force, 1.5f);
        for (int i = 0; i < 2; ++i) {
            ui::tile(c, layout::level[i], i == focus);
            ui::label(c, layout::level[i], i ? "Clear" : tracking_ ? "Stop" : "Start", 1.5f);
        }
    }

private:
    unsigned steps_ = 0;
    uint32_t last_ = 0, painted_ = 0, stepAt_ = 0, movedAt_ = 0;
    float g_ = 0;
    bool tracking_ = false, available_ = false, armed_ = false, moving_ = false;
};

} // namespace wolfy
