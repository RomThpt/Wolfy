#pragma once

#include <iterator>
#include <stdint.h>
#include "Menu.h"
#include <utility>

namespace wolfy {

enum class Screen { Launcher, Menu, Category, Developer, Remote, Level, Battery, Companion, Ports, Nearby, Radios, Themes, Native, Controls, Setup, Clock, Arrange, Sleep };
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
    static constexpr int firstNative = menu::firstNative;
    static constexpr int toolCount = menu::count;
    static_assert(toolCount <= Settings::capacity && firstNative == std::size(builtins));

    static constexpr AppDescriptor descriptor(int tool) {
        return tool < firstNative ? builtins[tool] : NativeApps::descriptors[tool - firstNative];
    }

    explicit Navigation(uint32_t now = 0) : lastInput_(now) {}

    const Settings& settings() const { return settings_; }
    bool applySettings(const Settings& value) {
        if (!value.valid(toolCount)) return false;
        settings_ = value;
        order_.load(value);
        return true;
    }

    bool canMove(int step) const { return order_.neighbor(settings_.tool(slot_), step) >= 0; }
    static const char* favoriteName(int tool) {
        return tool == menu::id<WalkieApp> ? "Messages" : descriptor(tool).title;
    }
    int selectedSlot() const { return slot_; }
    int favoriteSlot() const { return favorite_; }
    int utc = 0;
    int launcherUtc = -1;
    const char* message = "";

    Screen screen() const { return screen_; }
    int focus() const { return control_; }
    int nativeIndex() const { return screen_ == Screen::Native ? tool_ - firstNative : -1; }
    bool inMenu() const {
        return screen_ == Screen::Menu || screen_ == Screen::Category || screen_ == Screen::Developer;
    }
    int menuSize() const {
        if (screen_ == Screen::Developer) return std::size(demos);
        return screen_ == Screen::Menu ? int(std::size(menu::groups)) : menu::groups[category_].size;
    }
    const char* menuTitle() const {
        if (screen_ == Screen::Developer) return "Developer";
        return screen_ == Screen::Menu ? "Menu" : ui::categories[category_];
    }
    int menuTool(int index) const {
        if (screen_ == Screen::Developer) return demos[index];
        return screen_ == Screen::Menu ? -1 : order_.at(menu::groups[category_], index);
    }
    const char* menuLabel(int index) const {
        if (screen_ == Screen::Menu) return ui::categories[index];
        if (screen_ == Screen::Developer) {
            constexpr const char* labels[]{"Walkie demo", "LoRa Chat demo", "Mesh demo"};
            return labels[index];
        }
        const int tool = menuTool(index);
        if (tool == menu::setup) return "Device setup";
        if (tool == menu::id<WalkieApp>) return "Developer";
        return descriptor(tool).title;
    }

    bool demoRoute() const {
        return depth_ && parents_[depth_ - 1].screen == Screen::Developer;
    }

    // Only one action is available on entry. The route chooses the mode,
    // never a default activation or a selection carried across screens.
    void setSessionControls(bool active) {
        if (sessionControls_ == active) return;
        sessionControls_ = active;
        control_ = previousFocus_ = 0;
        cancelActivation();
    }
    int nativeAction(int pressed) const {
        if (sessionControls_ || pressed < 0) return pressed;
        if (nativeIndex() == NativeApps::indexOf<ChatApp>()) return demoRoute() ? 0 : 1;
        if (nativeIndex() == NativeApps::indexOf<MeshApp>()) return demoRoute() ? 1 : 0;
        return pressed;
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
            goBack();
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
        const bool cancelTap = gesture_ == Gesture::Touch &&
                               (input.key1 || input.key2 || !input.touchAvailable);
        if (pressed > 1 || cancelKey || cancelTap) {
            if (gesture_ == Gesture::Key1) control_ = previousFocus_;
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
                previousFocus_ = control_;
                const int count = inMenu() ? menuSize() : controls().count;
                if (count) control_ = (control_ + 1) % count;
                keyDown_ = now;
                gesture_ = Gesture::Key1;
            } else if (input.key2) {
                keyDown_ = now;
                gesture_ = Gesture::Key2;
            } else if (touch) {
                target_ = hit(input.x, input.y);
                gesture_ = Gesture::Touch;
                startX_ = maxX_ = input.x;
                startY_ = minY_ = maxY_ = input.y;
                horizontal_ = screen_ != Screen::Launcher && startX_ < 16;
                vertical_ = startY_ < layout::header.h || inMenu();
            }
            break;
        case Gesture::Key1:
            if (now - keyDown_ >= 700) {
                openControls();
                gesture_ = pressed ? Gesture::Consumed : Gesture::Idle;
            } else if (!pressed) {
                gesture_ = Gesture::Idle;
            }
            break;
        case Gesture::Touch:
            if (!pressed) {
                gesture_ = Gesture::Idle;
                if (horizontal_ && maxX_ - startX_ >= 60) goBack();
                else if (vertical_ && startY_ < layout::header.h && maxY_ - startY_ >= 45)
                    openControls();
                else if (target_ != miss) return activate(target_);
                else if (vertical_ && inMenu() && startY_ >= layout::header.h) {
                    if (startY_ - minY_ >= 32 && control_ + 1 < menuSize()) ++control_;
                    else if (maxY_ - startY_ >= 32 && control_ > 0) --control_;
                }
            } else {
                const bool movedX = input.x < startX_ - 24 || input.x > startX_ + 24;
                const bool movedY = input.y < startY_ - 24 || input.y > startY_ + 24;
                // Cancel the tap permanently even if the swipe falls short or reverses.
                if (movedX || movedY || hit(input.x, input.y) != target_) target_ = miss;
                if (movedX || (maxY_ > startY_ + 12 && input.y < maxY_ - 12) ||
                    (minY_ < startY_ - 12 && input.y > minY_ + 12)) vertical_ = false;
                if (movedY || input.x < maxX_ - 12) horizontal_ = false;
                if (input.y > maxY_) maxY_ = input.y;
                if (input.y < minY_) minY_ = input.y;
                if (input.x > maxX_) maxX_ = input.x;
            }
            break;
        case Gesture::Key2:
            // Also handle a release sampled just after the threshold.
            if (now - keyDown_ >= 700) {
                desktop();
                gesture_ = pressed ? Gesture::Consumed : Gesture::Idle;
            } else if (!pressed) {
                gesture_ = Gesture::Idle;
                return activate(focus());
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
    enum class Gesture { Idle, Key1, Key2, Touch, Consumed };
    static constexpr int miss = -1;
    static constexpr int back = -2;
    static constexpr int demos[]{menu::id<WalkieApp>, menu::id<ChatApp>, menu::id<MeshApp>};
    static constexpr Rect remoteControls[]{
        layout::remote[0], layout::remote[1], layout::remote[2], layout::remote[3], layout::title
    };
public:
    AppDescriptor controls() const {
        switch (screen_) {
        case Screen::Launcher: return {"Desktop", layout::desktop};
        case Screen::Remote: return {"Remote", remoteControls};
        case Screen::Controls: return {"Controls", layout::controls};
        case Screen::Setup:
        case Screen::Arrange: return {"Setup", layout::settings};
        case Screen::Clock: return {"Clock", layout::remote};
        case Screen::Sleep: return {"Sleep", layout::sleep};
        case Screen::Native:
            if (tool_ == menu::id<WalkieApp> && sessionControls_) return WalkieApp::demoDescriptor;
            if ((tool_ == menu::id<ChatApp> || tool_ == menu::id<MeshApp>) && !sessionControls_)
                return {"Start", layout::sessionStart};
            return NativeApps::descriptors[nativeIndex()];
        default: return descriptor(tool_);
        }
    }

private:
    void desktop() {
        depth_ = 0;
        sessionControls_ = false;
        screen_ = Screen::Launcher;
        control_ = 0;
        message = "";
    }

    void open(Screen screen, int index, int focus = 0) {
        parents_[depth_++] = {screen_, index};
        screen_ = screen;
        control_ = focus;
        message = "";
    }

    void goBack() {
        if (!depth_) return;
        const auto previous = screen_;
        sessionControls_ = false;
        const auto parent = parents_[--depth_];
        screen_ = parent.screen;
        control_ = parent.focus;
        message = "";
        if (screen_ == Screen::Category && previous == Screen::Native) {
            // A Library restore may have moved this app while it was open.
            const int index = order_.find(menu::groups[category_], tool_);
            if (index >= 0) control_ = index;
        }
    }

    void openControls() {
        desktop();
        open(Screen::Controls, 0);
    }

    Action configure(int index) {
        control_ = index;
        message = "";
        if (screen_ == Screen::Sleep) {
            goBack();
            return index ? Action::Sleep : Action::None;
        }
        if (screen_ == Screen::Clock) {
            if (index == 0) utc = (utc + 60) % 1440;
            if (index == 1) utc = utc / 60 * 60 + (utc + 1) % 60;
            if (index == 2) goBack();
            if (index == 3) return Action::SetClock;
        } else if (screen_ == Screen::Arrange) {
            const int id = settings_.tool(slot_);
            if (index == 0) slot_ = (slot_ + toolCount - 1) % toolCount;
            if (index == 1) slot_ = (slot_ + 1) % toolCount;
            if (index == 2 || index == 3) {
                const int other = order_.neighbor(id, index == 2 ? -1 : 1);
                if (other >= 0) {
                    const int next = settings_.position(other);
                    std::swap(settings_.order[slot_ - 4], settings_.order[next - 4]);
                    slot_ = next;
                    order_.load(settings_);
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
            case 3: open(Screen::Clock, index); return Action::ReadClock;
            case 4:
                slot_ = settings_.position(tool_);
                favorite_ = 0;
                open(Screen::Arrange, index);
                break;
            case 5: open(Screen::Sleep, index); break;
            }
        }
        return Action::Activate;
    }

    int hit(int x, int y) const {
        if (screen_ != Screen::Launcher && layout::back.contains(x, y)) return back;
        if (inMenu()) return layout::menuHit(x, y, control_, menuSize());
        const auto app = controls();
        for (int i = 0; i < app.count; ++i)
            if (app.controls[i].contains(x, y)) return i;
        return miss;
    }

    void openTool(int id, int index) {
        tool_ = id;
        open(id < firstNative ? screens[id] : Screen::Native, index, id == 0 ? 3 : 0);
    }

    Action activate(int index) {
        if (index == back) {
            goBack();
        } else if (screen_ == Screen::Launcher) {
            if (index == 0) open(Screen::Menu, index);
            else if (index == 1) open(Screen::Controls, index);
            else openTool(index == 2 ? 3 : 2, index);
        } else if (screen_ == Screen::Menu) {
            category_ = index;
            open(Screen::Category, index);
        } else if (screen_ == Screen::Category) {
            const int id = order_.at(menu::groups[category_], index);
            if (id == menu::setup) open(Screen::Setup, index);
            else if (id == menu::id<WalkieApp>) open(Screen::Developer, index);
            else openTool(id, index);
        } else if (screen_ == Screen::Developer) {
            openTool(demos[index], index);
        } else if (screen_ == Screen::Controls) {
            if (index == 4) open(Screen::Setup, index);
            else if (settings_.favorites[index] == menu::id<WalkieApp>) {
                category_ = 0;
                open(Screen::Category, index);
            } else openTool(settings_.favorites[index], index);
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
        } else if (controls().count) {
            if (cancelled_) return Action::None;
            control_ = index;
            return Action::Activate;
        }
        return Action::None;
    }

    Settings settings_;
    menu::Order order_;
    // Longest path: desktop > menu > settings > setup > clock/arrange/sleep.
    struct Parent { Screen screen; int focus; };
    Parent parents_[4]{};
    int depth_ = 0;
    int category_ = 0;
    int slot_ = 0;
    int favorite_ = 0;
    Screen screen_ = Screen::Launcher;
    int tool_ = 0;
    int control_ = 0;
    bool sessionControls_ = false;
    Gesture gesture_ = Gesture::Idle;
    int target_ = miss;
    int previousFocus_ = 0;
    int startX_ = 0, startY_ = 0, maxX_ = 0, maxY_ = 0, minY_ = 0;
    bool horizontal_ = false, vertical_ = false;
    uint32_t keyDown_ = 0;
    uint32_t lastInput_;
    bool awake_ = true;
    bool woke_ = false;
    bool ignoreTouch_ = false;
    bool cancelled_ = false;
    bool pending_ = false;
};

} // namespace wolfy
