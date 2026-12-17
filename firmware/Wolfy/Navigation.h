#pragma once

#include <iterator>
#include <stdint.h>
#include "Layout.h"

namespace wolfy {

enum class Screen { Launcher, Remote, Level, Battery, Companion, Ports, Nearby, Radios, Themes };
enum class Action { None, Power, Mute, VolumeDown, VolumeUp, Zero, Reset, Pet, Howl, Sound, Activate };

// Debounced levels. Coordinates describe a live contact, never a release.
struct Input {
    bool key1 = false;
    bool key2 = false;
    bool touch = false;
    int x = 0;
    int y = 0;
    bool touchAvailable = true;
    bool key2Pending = false; // Raw press still debouncing, never an action.
};

class Navigation {
    static constexpr Screen tools[]{
        Screen::Remote, Screen::Level, Screen::Battery, Screen::Companion,
        Screen::Ports, Screen::Nearby, Screen::Radios, Screen::Themes
    };

public:
    static constexpr int firstExtra = std::size(layout::tools);
    static constexpr int toolCount = std::size(tools);
    static_assert(toolCount - firstExtra <= int(std::size(layout::remote)));

    explicit Navigation(uint32_t now = 0) : lastInput_(now) {}

    Screen screen() const { return screen_; }
    int focus() const { return screen_ == Screen::Launcher ? tool_ : control_; }
    bool more() const { return screen_ == Screen::Launcher && tool_ >= firstExtra; }
    bool awake() const { return awake_; }
    bool woke() const { return woke_; }

    // A held Stop must not become Start when a session ends independently.
    // Back and the long KEY2 gesture remain available throughout shutdown.
    void cancelActivation() { cancelled_ = true; }

    // Poll even during idle periods. Screen changes never emit tool actions.
    Action update(uint32_t now, Input input, bool keepAwake = false) {
        if (keepAwake) lastInput_ = now;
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

        // Stop may have been pressed just before the session ended, with
        // KEY2 still debouncing. Keep cancellation until that press matures.
        const bool continuingPress = pending_ && (input.key2Pending || input.key2);
        pending_ = input.key2Pending;
        switch (gesture_) {
        case Gesture::Idle:
            if (!continuingPress) cancelled_ = false;
            if (input.key1) {
                if (screen_ == Screen::Launcher) {
                    tool_ = (tool_ + 1) % toolCount;
                } else if (screen_ == Screen::Companion || screen_ == Screen::Themes) {
                    control_ = (control_ + 1) % 3;
                } else if (screen_ == Screen::Remote || screen_ == Screen::Ports) {
                    control_ = (control_ + 1) % 4;
                } else if (screen_ == Screen::Level || screen_ == Screen::Nearby ||
                           screen_ == Screen::Radios) {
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
    static constexpr int page = -3;
    template<int N>
    static int find(const Rect (&rects)[N], int x, int y) {
        for (int i = 0; i < N; ++i) {
            if (rects[i].contains(x, y)) return i;
        }
        return miss;
    }

    int hit(int x, int y) const {
        if (screen_ == Screen::Launcher) {
            if (layout::page.contains(x, y)) return page;
            if (!more()) return find(layout::tools, x, y);
            const int index = find(layout::remote, x, y);
            return index != miss && index + firstExtra < toolCount ? index + firstExtra : miss;
        }
        if (layout::back.contains(x, y)) return back;
        if (screen_ == Screen::Themes) return find(layout::themes, x, y);
        if (screen_ == Screen::Companion) return find(layout::companion, x, y);
        if (screen_ == Screen::Remote || screen_ == Screen::Ports) return find(layout::remote, x, y);
        if (screen_ == Screen::Level || screen_ == Screen::Nearby || screen_ == Screen::Radios)
            return find(layout::level, x, y);
        return miss;
    }

    Action activate(int index) {
        if (index == back) {
            screen_ = Screen::Launcher;
        } else if (index == page) {
            tool_ = more() ? 0 : firstExtra;
        } else if (screen_ == Screen::Launcher) {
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
        } else if (screen_ == Screen::Ports || screen_ == Screen::Nearby ||
                   screen_ == Screen::Radios || screen_ == Screen::Themes) {
            if (cancelled_) return Action::None;
            control_ = index;
            return Action::Activate;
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
    bool cancelled_ = false;
    bool pending_ = false;
};

} // namespace wolfy
