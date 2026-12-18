#pragma once

#include <iterator>
#include <stdint.h>
#include "NativeApps.h"
#include "Settings.h"
#include <utility>

namespace wolfy {

enum class Screen { Launcher, Remote, Level, Battery, Companion, Ports, Nearby, Radios, Themes, Native, Controls, Setup, Clock, Arrange, Sleep };
enum class Action { None, Power, Mute, VolumeDown, VolumeUp, NextProfile, Zero, Reset, Pet, Howl, Sound, Activate, ReadClock, SetClock, Sleep };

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
    static constexpr Screen screens[]{
        Screen::Remote, Screen::Level, Screen::Battery, Screen::Companion,
        Screen::Ports, Screen::Nearby, Screen::Radios, Screen::Themes
    };
    static constexpr AppDescriptor builtins[]{
        {"Remote", layout::remote}, {"Level", layout::level}, {"Battery"},
        {"Wolfy", layout::companion}, {"Ports", layout::remote}, {"Nearby", layout::nearby},
        {"Radios", layout::radios}, {"Themes", layout::themes}
    };
    static_assert(std::size(screens) == std::size(builtins));

public:
    static constexpr int pageSize = std::size(layout::remote);
    static_assert(pageSize == std::size(layout::tools));
    static constexpr int firstNative = std::size(builtins);
    static constexpr int toolCount = firstNative + NativeApps::count;
    static constexpr int pageCount = (toolCount + pageSize - 1) / pageSize;
    static_assert(toolCount <= Settings::capacity && pageSize == 4 && firstNative == 8);

    static constexpr AppDescriptor descriptor(int tool) {
        return tool < firstNative ? builtins[tool] : NativeApps::descriptors[tool - firstNative];
    }

    explicit Navigation(uint32_t now = 0) : lastInput_(now) {}

    const Settings& settings() const { return settings_; }
    bool applySettings(const Settings& value) {
        if (!value.valid(toolCount)) return false;
        const int id = settings_.tool(tool_);
        settings_ = value;
        tool_ = value.position(id);
        return true;
    }

    int selectedSlot() const { return slot_; }
    int favoriteSlot() const { return favorite_; }
    int utc = 0;
    int launcherUtc = -1;
    const char* message = "";

    Screen screen() const { return screen_; }
    int focus() const { return screen_ == Screen::Launcher ? tool_ : control_; }
    int pageIndex() const { return tool_ / pageSize; }
    bool more() const { return screen_ == Screen::Launcher && pageIndex() != 0; }
    int nativeIndex() const {
        if (screen_ != Screen::Native) return -1;
        return shortcut_ >= 0 ? shortcut_ : settings_.tool(tool_) - firstNative;
    }

    bool openNativeShortcut(int index) {
        if (screen_ != Screen::Native || shortcut_ >= 0 || index < 0 || index >= NativeApps::count)
            return false;
        shortcutFocus_ = control_;
        show(Screen::Native);
        shortcut_ = index;
        return true;
    }

    void setWalkieDemo(bool active) {
        if (walkieDemo_ == active) return;
        walkieDemo_ = active;
        if (nativeIndex() == NativeApps::indexOf<WalkieApp>())
            control_ = active ? 0 : WalkieApp::demoControl;
    }
    bool awake() const { return awake_; }
    bool woke() const { return woke_; }

    // A held Stop must not become Start when a session ends independently.
    // Back and the long KEY2 gesture remain available throughout shutdown.
    void cancelActivation() { cancelled_ = true; }

    // Poll even during idle periods. Screen changes never emit tool actions.
    Action update(uint32_t now, Input input, bool keepAwake = false, bool displayReady = true) {
        if (keepAwake) lastInput_ = now;
        if (!input.touchAvailable) {
            ignoreTouch_ = true;
        } else if (!input.touch) {
            ignoreTouch_ = false;
        }
        const bool touch = input.touch && !ignoreTouch_;
        const int pressed = input.key1 + input.key2 + touch;

        if (gesture_ == Gesture::Idle && screen_ != Screen::Level &&
            now - lastInput_ >= (settings_.saver && screen_ != Screen::Themes ? 15000u : 30000u)) {
            awake_ = false;
        }
        if ((!awake_ || !displayReady) && (screen_ == Screen::Sleep || screen_ == Screen::Clock))
            show(Screen::Setup);
        if (!displayReady) cancelled_ = true;
        if (pressed || gesture_ != Gesture::Idle) {
            lastInput_ = now;
        }
        woke_ = !awake_ && pressed;
        if (woke_) {
            awake_ = true;
            gesture_ = Gesture::Consumed;
        }

        // A chord or a handoff without a neutral sample cancels both inputs.
        const bool cancelKey = (gesture_ == Gesture::Key2 && (input.key1 || touch)) ||
                               (gesture_ == Gesture::Key1 && (input.key2 || touch));
        const bool cancelTap = (gesture_ == Gesture::Tap || gesture_ == Gesture::Header) &&
                               (input.key1 || input.key2 || !input.touchAvailable);
        if (pressed > 1 || cancelKey || cancelTap) {
            if (gesture_ == Gesture::Key1) tool_ = previousTool_;
            gesture_ = Gesture::Consumed;
        }

        // Stop may have been pressed just before the session ended, with
        // KEY2 still debouncing. Keep cancellation until that press matures.
        const bool continuingPress = pending_ && (input.key2Pending || input.key2);
        pending_ = input.key2Pending;
        switch (gesture_) {
        case Gesture::Idle:
            if (!continuingPress && displayReady) cancelled_ = false;
            if (input.key1) {
                if (screen_ == Screen::Launcher) {
                    // Keep the immediate KEY1 highlight. Holding restores the
                    // original selection before opening the control center.
                    previousTool_ = tool_;
                    tool_ = (tool_ + 1) % toolCount;
                    keyDown_ = now;
                    gesture_ = Gesture::Key1;
                } else {
                    const int count = current().count;
                    if (count) control_ = (control_ + 1) % count;
                    gesture_ = Gesture::Consumed;
                }
            } else if (input.key2) {
                keyDown_ = now;
                gesture_ = Gesture::Key2;
            } else if (touch) {
                target_ = hit(input.x, input.y);
                if (screen_ == Screen::Launcher && layout::header.contains(input.x, input.y)) {
                    gesture_ = Gesture::Header;
                    startX_ = input.x;
                    startY_ = bottom_ = lastY_ = input.y;
                } else {
                    gesture_ = target_ == miss ? Gesture::Consumed : Gesture::Tap;
                }
            }
            break;
        case Gesture::Key1:
            if (now - keyDown_ >= 700) {
                tool_ = previousTool_;
                openControls();
                gesture_ = pressed ? Gesture::Consumed : Gesture::Idle;
            } else if (!pressed) {
                gesture_ = Gesture::Idle;
            }
            break;
        case Gesture::Header:
            if (!pressed) {
                gesture_ = Gesture::Idle;
                if (lastY_ - startY_ >= 45) openControls();
                else if (target_ == page) return activate(page);
            } else {
                if (hit(input.x, input.y) != target_) target_ = miss;
                if (input.y > bottom_) bottom_ = input.y;
                if (input.x < startX_ - 24 || input.x > startX_ + 24 || input.y < bottom_ - 12)
                    gesture_ = Gesture::Consumed;
                lastY_ = input.y;
            }
            break;
        case Gesture::Key2:
            // Also handle a release sampled just after the threshold.
            if (now - keyDown_ >= 700) {
                show(Screen::Launcher);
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
    enum class Gesture { Idle, Key1, Key2, Header, Tap, Consumed };
    static constexpr int miss = -1;
    static constexpr int back = -2;
    static constexpr int page = -3;
    static constexpr Rect remoteControls[]{
        layout::remote[0], layout::remote[1], layout::remote[2], layout::remote[3], layout::title
    };
    AppDescriptor current() const {
        switch (screen_) {
        case Screen::Remote: return {"Remote", remoteControls};
        case Screen::Controls: return {"Controls", layout::controls};
        case Screen::Setup:
        case Screen::Arrange: return {"Setup", layout::settings};
        case Screen::Clock: return {"Clock", layout::remote};
        case Screen::Sleep: return {"Sleep", layout::sleep};
        case Screen::Native:
            if (walkieDemo_ && nativeIndex() == NativeApps::indexOf<WalkieApp>())
                return WalkieApp::demoDescriptor;
            return NativeApps::descriptors[nativeIndex()];
        default: return descriptor(settings_.tool(tool_));
        }
    }

    void show(Screen screen, int focus = 0) {
        screen_ = screen;
        shortcut_ = -1;
        control_ = focus;
        message = "";
    }

    void openControls() { show(Screen::Controls); }

    Action configure(int index) {
        control_ = index;
        message = "";
        if (screen_ == Screen::Sleep) {
            show(Screen::Setup);
            return index ? Action::Sleep : Action::None;
        }
        if (screen_ == Screen::Clock) {
            if (index == 0) utc = (utc + 60) % 1440;
            if (index == 1) utc = utc / 60 * 60 + (utc + 1) % 60;
            if (index == 2) show(Screen::Setup);
            if (index == 3) return Action::SetClock;
        } else if (screen_ == Screen::Arrange) {
            const int id = settings_.tool(slot_);
            if (index == 0) slot_ = (slot_ + toolCount - 1) % toolCount;
            if (index == 1) slot_ = (slot_ + 1) % toolCount;
            if (index == 2 || index == 3) {
                const int next = slot_ + (index == 2 ? -1 : 1);
                if (slot_ >= 4 && next >= 4 && next < toolCount) {
                    const int selected = settings_.tool(tool_);
                    std::swap(settings_.order[slot_ - 4], settings_.order[next - 4]);
                    slot_ = next;
                    tool_ = settings_.position(selected);
                }
            }
            if (index == 4) favorite_ = (favorite_ + 1) % 4;
            if (index == 5) {
                auto& target = settings_.favorites[favorite_];
                for (auto& old : settings_.favorites)
                    if (old == id) old = target;
                target = id;
            }
        } else {
            switch (index) {
            case 0:
                if (!settings_.sound) settings_.sound = settings_.volume = 1;
                else if (settings_.volume < 3) ++settings_.volume;
                else settings_.sound = 0;
                break;
            case 1: settings_.dim ^= 1; break;
            case 2: settings_.saver ^= 1; break;
            case 3: show(Screen::Clock); return Action::ReadClock;
            case 4:
                slot_ = tool_;
                favorite_ = 0;
                show(Screen::Arrange);
                break;
            case 5: show(Screen::Sleep); break;
            }
        }
        return Action::Activate;
    }

    int hit(int x, int y) const {
        if (screen_ == Screen::Launcher) {
            if (layout::page.contains(x, y)) return page;
            const auto* tiles = more() ? layout::remote : layout::tools;
            const int start = pageIndex() * pageSize;
            for (int i = 0; i < pageSize && start + i < toolCount; ++i)
                if (tiles[i].contains(x, y)) return start + i;
            return miss;
        }
        if (layout::back.contains(x, y)) return back;
        const auto app = current();
        for (int i = 0; i < app.count; ++i)
            if (app.controls[i].contains(x, y)) return i;
        return miss;
    }

    Action activate(int index) {
        if (index == back) {
            if (screen_ == Screen::Setup) openControls();
            else if (screen_ == Screen::Clock || screen_ == Screen::Arrange || screen_ == Screen::Sleep)
                show(Screen::Setup);
            else if (shortcut_ >= 0) show(Screen::Native, shortcutFocus_);
            else show(Screen::Launcher);
        } else if (index == page) {
            tool_ = ((pageIndex() + 1) % pageCount) * pageSize;
        } else if (screen_ == Screen::Launcher || screen_ == Screen::Controls) {
            if (screen_ == Screen::Controls && index == pageSize) {
                show(Screen::Setup);
                return Action::None;
            }
            tool_ = screen_ == Screen::Launcher ? index : settings_.position(settings_.favorites[index]);
            const int id = settings_.tool(tool_);
            show(id < firstNative ? screens[id] : Screen::Native, id == 0 ? 3 : 0);
        } else if (screen_ == Screen::Setup || screen_ == Screen::Arrange ||
                   screen_ == Screen::Sleep || screen_ == Screen::Clock) {
            if (!cancelled_) return configure(index);
        } else if (screen_ == Screen::Companion) {
            constexpr Action controls[]{Action::Pet, Action::Howl, Action::Sound};
            control_ = index;
            if (index == 2 && !cancelled_) settings_.sound ^= 1;
            return controls[index];
        } else if (screen_ == Screen::Remote) {
            if (cancelled_) return Action::None;
            constexpr Action commands[]{
                Action::Power, Action::Mute, Action::VolumeDown, Action::VolumeUp, Action::NextProfile
            };
            control_ = index;
            return commands[index];
        } else if (screen_ == Screen::Level) {
            control_ = index;
            return index == 0 ? Action::Zero : Action::Reset;
        } else if (current().count) {
            if (cancelled_) return Action::None;
            control_ = index;
            return Action::Activate;
        }
        return Action::None;
    }

    Settings settings_;
    int slot_ = 0;
    int favorite_ = 0;
    Screen screen_ = Screen::Launcher;
    int tool_ = 0;
    int control_ = 0;
    int shortcut_ = -1, shortcutFocus_ = 0;
    bool walkieDemo_ = false;
    Gesture gesture_ = Gesture::Idle;
    int target_ = miss;
    int previousTool_ = 0;
    int startX_ = 0, startY_ = 0, bottom_ = 0, lastY_ = 0;
    uint32_t keyDown_ = 0;
    uint32_t lastInput_;
    bool awake_ = true;
    bool woke_ = false;
    bool ignoreTouch_ = false;
    bool cancelled_ = false;
    bool pending_ = false;
};

} // namespace wolfy
