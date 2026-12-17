#pragma once

#include "AppSDK.h"
#include "Firmware.h"
#include "ToolboxView.h"

namespace wolfy {

class UpdateApp {
    using State = firmware::State;
    static constexpr Rect controls[]{{4, 91, 112, 40}, {124, 91, 112, 40}};

public:
    static constexpr AppDescriptor descriptor{"Update", controls};

    State state() const { return state_; }
    bool active() const { return state_ == State::Receiving || state_ == State::Verified; }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char*) {
        if (state_ == State::Installed) return false;
        auto& device = devices.updates;
        if (!active()) {
            if (pressed != 0) return false;
            state_ = device.start() ? State::Receiving : State::Failed;
            started_ = now;
            percent_ = 0;
            return true;
        }
        if (pressed == 0 || now - started_ >= (state_ == State::Receiving ? 120000u : 30000u)) {
            device.cancel();
            state_ = pressed == 0 ? State::Cancelled : State::Timeout;
            return true;
        }
        if (state_ == State::Verified) {
            if (pressed != 1) return false;
            state_ = device.install();
            return true;
        }
        state_ = device.poll(now);
        if (state_ == State::Verified) {
            started_ = now;
            release_ = device.release();
        }
        const int previous = percent_;
        percent_ = device.percent();
        return state_ != State::Receiving || previous != percent_;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (active()) devices.updates.cancel();
        if (state_ != State::Installed) state_ = State::Idle;
    }

    template<class Canvas>
    void render(Canvas& canvas, int focus) const {
        char status[40];
        switch (state_) {
        case State::Idle: std::strcpy(status, "Signed firmware only"); break;
        case State::Receiving: std::snprintf(status, sizeof status, "USB ready  %d%%", percent_); break;
        case State::Verified:
            std::snprintf(status, sizeof status, "Verified v%lu", (unsigned long)release_);
            break;
        case State::Installed: std::strcpy(status, "Restart to apply"); break;
        case State::Cancelled: std::strcpy(status, "Cancelled"); break;
        case State::Timeout: std::strcpy(status, "Timed out"); break;
        case State::Failed: std::strcpy(status, "Update failed"); break;
        }
        ui::label(canvas, {4, 35, 232, 18}, firmware::build, 1, ui::muted);
        ui::label(canvas, {4, 54, 232, 32}, status, 1.5f, ui::amber);
        for (int i = 0; i < 2; ++i) {
            ui::tile(canvas, controls[i], focus == i);
            const bool enabled = i == 0 ? state_ != State::Installed : state_ == State::Verified;
            ui::label(canvas, controls[i], i ? "Install" : active() ? "Cancel" : "Start USB",
                      1.5f, enabled ? ui::white : ui::muted);
        }
    }

private:
    uint32_t started_ = 0, release_ = 0;
    int percent_ = 0;
    State state_ = State::Idle;
};

} // namespace wolfy
