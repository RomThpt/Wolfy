#pragma once

#include <stdint.h>
#include "Layout.h"

namespace wolfy {

enum class Screen { Launcher, Remote, Level, Battery, Companion };
enum class Action { None, Power, Mute, VolumeDown, VolumeUp, Zero, Reset, Pet, Howl, Sound };

// Debounced levels. Coordinates describe a live contact, never a release.
struct Input {
    bool key1 = false;
    bool key2 = false;
    bool touch = false;
    int x = 0;
    int y = 0;
    bool touchAvailable = true;
};

class Navigation {
public:
    explicit Navigation(uint32_t now = 0) : lastInput_(now) {}

    Screen screen() const { return screen_; }
    int focus() const { return screen_ == Screen::Launcher ? tool_ : control_; }
    bool awake() const { return awake_; }
    bool woke() const { return woke_; }

    // Poll even during idle periods. Screen changes never emit tool actions.
    Action update(uint32_t now, Input input) {
        if (!input.touchAvailable) {
            ignoreTouch_ = true;
        } else if (!input.touch) {
            ignoreTouch_ = false;
        }
        const bool touch = input.touch && !ignoreTouch_;
        const int pressed = input.key1 + input.key2 + touch;

        if (gesture_ == Gesture::Idle && screen_ != Screen::Level &&
            now - lastInput_ >= 30000) {
            awake_ = false;
        }
        if (pressed || gesture_ != Gesture::Idle) {
            lastInput_ = now;
        }
        woke_ = !awake_ && pressed;
        if (woke_) {
            awake_ = true;
            gesture_ = Gesture::Consumed;
        }

        // A chord or a handoff without a neutral sample cancels both inputs.
        const bool cancelKey = gesture_ == Gesture::Key2 && (input.key1 || touch);
        const bool cancelTap = gesture_ == Gesture::Tap &&
                               (input.key1 || input.key2 || !input.touchAvailable);
        if (pressed > 1 || cancelKey || cancelTap) {
            gesture_ = Gesture::Consumed;
        }

        switch (gesture_) {
        case Gesture::Idle:
            if (input.key1) {
                if (screen_ == Screen::Launcher) {
                    tool_ = (tool_ + 1) % 4;
                } else if (screen_ == Screen::Companion) {
                    control_ = (control_ + 1) % 3;
                } else if (screen_ == Screen::Remote) {
                    control_ = (control_ + 1) % 4;
                } else if (screen_ == Screen::Level) {
                    control_ = (control_ + 1) % 2;
                }
                gesture_ = Gesture::Consumed;
            } else if (input.key2) {
                keyDown_ = now;
                gesture_ = Gesture::Key2;
            } else if (touch) {
                target_ = hit(input.x, input.y);
                gesture_ = target_ == miss ? Gesture::Consumed : Gesture::Tap;
            }
            break;
        case Gesture::Key2:
            // Also handle a release sampled just after the threshold.
            if (now - keyDown_ >= 700) {
                screen_ = Screen::Launcher;
                gesture_ = pressed ? Gesture::Consumed : Gesture::Idle;
            } else if (!pressed) {
                gesture_ = Gesture::Idle;
                return activate(focus());
            }
            break;
        case Gesture::Tap:
            if (!pressed) {
                gesture_ = Gesture::Idle;
                return activate(target_);
            }
            if (hit(input.x, input.y) != target_) {
                gesture_ = Gesture::Consumed;
            }
            break;
        case Gesture::Consumed:
            if (!pressed) {
                gesture_ = Gesture::Idle;
            }
            break;
        }
        return Action::None;
    }

private:
    enum class Gesture { Idle, Key2, Tap, Consumed };
    static constexpr int miss = -1;
    static constexpr int back = -2;

    template<int N>
    static int find(const Rect (&rects)[N], int x, int y) {
        for (int i = 0; i < N; ++i) {
            if (rects[i].contains(x, y)) return i;
        }
        return miss;
    }

    int hit(int x, int y) const {
        if (screen_ == Screen::Launcher) return find(layout::tools, x, y);
        if (layout::back.contains(x, y)) return back;
        if (screen_ == Screen::Companion) return find(layout::companion, x, y);
        if (screen_ == Screen::Remote) return find(layout::remote, x, y);
        if (screen_ == Screen::Level) return find(layout::level, x, y);
        return miss;
    }

    Action activate(int index) {
        if (index == back) {
            screen_ = Screen::Launcher;
        } else if (screen_ == Screen::Launcher) {
            constexpr Screen tools[]{Screen::Remote, Screen::Level, Screen::Battery, Screen::Companion};
            tool_ = index;
            screen_ = tools[index];
            control_ = screen_ == Screen::Remote ? 3 : 0;
        } else if (screen_ == Screen::Companion) {
            constexpr Action controls[]{Action::Pet, Action::Howl, Action::Sound};
            control_ = index;
            return controls[index];
        } else if (screen_ == Screen::Remote) {
            constexpr Action commands[]{
                Action::Power, Action::Mute, Action::VolumeDown, Action::VolumeUp
            };
            control_ = index;
            return commands[index];
        } else if (screen_ == Screen::Level) {
            control_ = index;
            return index == 0 ? Action::Zero : Action::Reset;
        }
        return Action::None;
    }

    Screen screen_ = Screen::Launcher;
    int tool_ = 0;
    int control_ = 0;
    Gesture gesture_ = Gesture::Idle;
    int target_ = miss;
    uint32_t keyDown_ = 0;
    uint32_t lastInput_;
    bool awake_ = true;
    bool woke_ = false;
    bool ignoreTouch_ = false;
};

} // namespace wolfy
