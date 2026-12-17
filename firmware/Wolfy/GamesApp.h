#pragma once

#include <cstdio>
#include <optional>
#include "AppSDK.h"
#include "DailyMotion.h"
#include "Life.h"
#include "ToolboxView.h"

namespace wolfy {

class GamesApp {
    enum class State { Ready, Play, Won, Miss };
    static constexpr int goal = 4;
    static constexpr uint32_t fallMs = 2500, revealMs = 3000, answerMs = 15000;

public:
    static constexpr AppDescriptor descriptor{"Games", layout::themes};

    bool active() const { return state_ == State::Play; }
    std::optional<LifeEvent> takeEvent() {
        const auto result = event_;
        event_.reset();
        return result;
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char*) {
        if (!active()) {
            if (pressed < 0) return false;
            if (pressed == 0) start(now);
            else {
                echo_ = pressed == 2;
                state_ = State::Ready;
            }
            return true;
        }
        if (pressed == 0) {
            state_ = State::Ready;
            return true;
        }

        const bool previous = available_;
        const int move = direction(now, pressed, devices.dailyMotion);
        if (echo_) {
            if (now - start_ >= revealMs + answerMs) return finish(false);
            if (now - start_ >= revealMs && move) {
                if (move != pattern_[score_]) return finish(false);
                if (++score_ == goal) return finish(true);
            }
        } else {
            // Resolve the previous drop before accepting the next move.
            if (now - start_ >= fallMs) {
                if (lane_ != pattern_[score_]) return finish(false);
                if (++score_ == goal) return finish(true);
                start_ = now;
            }
            if (lane_ + move >= 0 && lane_ + move <= 2) lane_ += move;
        }
        elapsed_ = now - start_;
        if (previous == available_ && !move && now - painted_ < 50) return false;
        painted_ = now;
        return true;
    }

    template<class Devices>
    void leave(Devices&) { *this = {}; }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        const char* buttons[]{active() ? "Stop" : "Start", active() ? "Left" : "Net",
                              active() ? "Right" : "Echo"};
        for (int i = 0; i < 3; ++i) {
            ui::tile(c, layout::themes[i], i == focus);
            ui::label(c, layout::themes[i], buttons[i], 1.5f);
        }
        if (!active()) {
            const char* status = state_ == State::Won ? "You won!" : state_ == State::Miss ? "Miss" :
                                 echo_ ? "Repeat 4 arrows" : "Catch 4 moons";
            ui::label(c, {4, 36, 162, 25}, echo_ ? "Echo Pass" : "Moon Net", 2);
            ui::label(c, {4, 64, 162, 24}, status, 1.5f, ui::amber);
            ui::label(c, {4, 91, 162, 18}, "Tilt or use Left / Right", 1);
            ui::label(c, {4, 109, 162, 18}, "Level between tilts", 1, ui::muted);
            return;
        }
        char score[16];
        std::snprintf(score, sizeof score, "%d/%d", score_, goal);
        ui::label(c, {4, 34, 50, 16}, score, 1.5f);
        ui::label(c, {54, 34, 112, 16}, available_ ? "Tilt or buttons" : "No IMU / buttons", 1, ui::muted);
        if (echo_) {
            const bool showing = elapsed_ < revealMs;
            ui::label(c, {4, 55, 162, 18}, showing ? "Remember" : "Your turn", 1.5f);
            for (int i = 0; i < goal; ++i) {
                const Rect r{8 + 40 * i, 78, 34, 34};
                c.fillRoundRect(r.x, r.y, r.w, r.h, 6, ui::panel);
                const char* mark = showing ? (pattern_[i] == 1 ? ">" : "<") : i < score_ ? "+" : "?";
                ui::label(c, r, mark, 3, i < score_ ? ui::mint : ui::white);
            }
            const auto time = showing ? revealMs : answerMs;
            const auto remaining = showing ? time - elapsed_ : time + revealMs - elapsed_;
            c.fillRect(8, 120, 1 + 153 * remaining / time, 6, ui::amber);
        } else {
            for (int i = 0; i < 3; ++i) c.fillRoundRect(6 + 54 * i, 53, 50, 76, 5, ui::panel);
            const int x = 31 + 54 * pattern_[score_];
            c.fillCircle(x, 62 + 49 * elapsed_ / fallMs, 7, ui::amber);
            const int net = 31 + 54 * lane_;
            c.fillRect(net - 17, 120, 34, 5, ui::white);
            c.fillRect(net - 17, 114, 4, 6, ui::white);
            c.fillRect(net + 13, 114, 4, 6, ui::white);
        }
    }

private:
    void start(uint32_t now) {
        start_ = painted_ = now;
        elapsed_ = 0;
        score_ = 0;
        lane_ = 1;
        armed_ = available_ = false;
        state_ = State::Play;
        // The start time varies each challenge. Consecutive moons change lanes.
        uint32_t seed = now;
        int target = lane_;
        for (auto& step : pattern_) {
            seed = 1664525u * seed + 1013904223u;
            const bool right = seed >> 31;
            target = (target + (right ? 1 : 2)) % 3;
            step = echo_ ? (right ? 1 : -1) : target;
        }
    }

    bool finish(bool won) {
        state_ = won ? State::Won : State::Miss;
        event_ = won ? LifeEvent::Win : LifeEvent::Miss;
        return true;
    }

    int direction(uint32_t now, int pressed, const DailyMotionSample& sample) {
        int tilt = 0;
        if (now - last_ >= 100 || (sample.fresh && !sample.valid())) armed_ = available_ = false;
        if (sample.valid()) {
            available_ = true;
            last_ = now;
            if (std::fabs(sample.x) < 0.12f) armed_ = true;
            if (armed_ && std::fabs(sample.x) > 0.32f) {
                tilt = sample.x > 0 ? 1 : -1;
                armed_ = false;
            }
        }
        return pressed == 1 ? -1 : pressed == 2 ? 1 : tilt;
    }

    State state_ = State::Ready;
    bool echo_ = false, armed_ = false, available_ = false;
    int lane_ = 1, score_ = 0, pattern_[goal]{};
    uint32_t start_ = 0, elapsed_ = 0, last_ = 0, painted_ = 0;
    std::optional<LifeEvent> event_;
};

} // namespace wolfy
