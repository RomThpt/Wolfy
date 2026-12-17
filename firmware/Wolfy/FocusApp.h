#pragma once

#include <cstdio>
#include <optional>
#include "AppSDK.h"
#include "Life.h"
#include "ToolboxView.h"

namespace wolfy {

class FocusApp {
    enum class Mode { Pomodoro, Timer, Stopwatch };
    static constexpr Rect controls[]{
        layout::themes[0], layout::themes[1], layout::themes[2],
        {4, 101, 79, 30}, {87, 101, 79, 30}
    };

public:
    static constexpr AppDescriptor descriptor{"Focus", controls};

    bool active() const { return running_; }
    std::optional<LifeEvent> takeEvent() {
        const auto result = event_;
        event_.reset();
        return result;
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices&, const char*) {
        if (pressed == 1) {
            reset();
            return true;
        }
        const auto before = seconds();
        if (running_) {
            const auto delta = now - last_;
            last_ = now;
            if (delta >= duration() - elapsed_) {
                running_ = false;
                elapsed_ = duration();
                if (mode_ != Mode::Stopwatch && !rest_) event_ = LifeEvent::Focus;
                return true; // Never turn Pause into Start on the same poll.
            }
            elapsed_ += delta;
        }
        if (pressed == 0) {
            if (elapsed_ == duration()) {
                elapsed_ = 0;
                if (mode_ == Mode::Pomodoro) rest_ = !rest_;
            }
            running_ = !running_;
            last_ = now;
        } else if (pressed == 2 && !running_) {
            mode_ = Mode((int(mode_) + 1) % 3);
            reset();
        } else if (adjustable()) {
            if (pressed == 3 && minutes_ > 1) --minutes_;
            if (pressed == 4 && minutes_ < 99) ++minutes_;
        }
        return pressed >= 0 || before != seconds();
    }

    template<class Devices>
    void leave(Devices&) { *this = {}; }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        const bool finished = elapsed_ == duration();
        const bool watch = mode_ == Mode::Stopwatch;
        const char* name = watch ? "Stopwatch" : mode_ == Mode::Timer ? "Timer" :
                           rest_ ? "Short break" : "Pomodoro";
        const char* state = finished ? "Done" : running_ ? "Running" : elapsed_ ? "Paused" : "Ready";
        char time[16];
        const unsigned s = seconds();
        if (watch) std::snprintf(time, sizeof time, "%02u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
        else std::snprintf(time, sizeof time, "%02u:%02u", s / 60, s % 60);
        ui::label(c, {4, 34, 162, 18}, name, 1.5f);
        ui::label(c, {4, 52, 162, 28}, time, 3, finished ? ui::mint : ui::white);
        ui::label(c, {4, 80, 162, 18}, state, 1.5f, ui::muted);
        const char* start = running_ ? "Pause" : !elapsed_ ? "Start" : !finished ? "Resume" :
                            mode_ != Mode::Pomodoro ? "Again" : rest_ ? "Work" : "Break";
        const char* labels[]{start, "Reset", "Mode", "-1 min", "+1 min"};
        for (int i = 0; i < descriptor.count; ++i) {
            const bool enabled = i < 2 || (i == 2 && !running_) ||
                                 (adjustable() && (i == 3 ? minutes_ > 1 : minutes_ < 99));
            ui::tile(c, controls[i], i == focus);
            ui::label(c, controls[i], enabled ? labels[i] : "-", 1.5f, enabled ? ui::white : ui::muted);
        }
    }

private:
    uint32_t duration() const {
        if (mode_ == Mode::Stopwatch) return 359999000; // 99:59:59
        if (mode_ == Mode::Timer) return minutes_ * 60000;
        return (rest_ ? 5 : 25) * 60000;
    }
    unsigned seconds() const {
        return mode_ == Mode::Stopwatch ? elapsed_ / 1000 : (duration() - elapsed_ + 999) / 1000;
    }
    bool adjustable() const { return mode_ == Mode::Timer && !running_ && !elapsed_; }
    void reset() {
        elapsed_ = 0;
        running_ = rest_ = false;
    }

    Mode mode_ = Mode::Pomodoro;
    uint32_t last_ = 0, elapsed_ = 0;
    int minutes_ = 5;
    bool running_ = false, rest_ = false;
    std::optional<LifeEvent> event_;
};

} // namespace wolfy
