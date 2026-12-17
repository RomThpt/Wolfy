#pragma once

#include <cmath>
#include <cstdio>
#include <cstring>
#include "AppSDK.h"
#include "ToolboxView.h"

namespace wolfy {

enum class HidLink { Waiting, Ready, Lost };

template<bool Mouse>
class HidApp {
    enum class State { Idle, Pairing, Ready, Enabled, Timeout, Lost, NoGyro };
    static constexpr Rect controls[]{
        {4, 65, 113, 31}, {123, 65, 113, 31}, {4, 100, Mouse ? 232 : 113, 31}, {123, 100, 113, 31}
    };
    static constexpr Rect mouseControls[]{controls[0], controls[1], controls[2]};

public:
    static constexpr AppDescriptor descriptor = Mouse ? AppDescriptor{"Air Mouse", mouseControls}
                                                      : AppDescriptor{"Media", controls};
    static constexpr uint32_t limitMs = 120000;

    bool ready() const { return state_ == State::Ready; }
    bool pointing() const { return Mouse && state_ == State::Enabled; }
    bool active() const { return state_ == State::Pairing || ready() || state_ == State::Enabled; }
    bool stopping() const { return stopping_; }

    // The shell polls this even while blank, before routing the next action.
    template<class Hid>
    bool retry(Hid& hid) {
        if (!stopping_ || !hid.stop()) return false;
        stopping_ = false;
        return true;
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radio) {
        auto& hid = devices.hid;
        if (stopping_) return false;
        if (!active()) {
            if (pressed != 0 || std::strcmp(radio, "Off") != 0) return false;
            if (!hid.start(Mouse)) return finish(hid, State::Lost);
            state_ = State::Pairing;
            started_ = now;
            seconds_ = limitMs / 1000;
            return true;
        }

        if (pressed == 0) return finish(hid, State::Idle);
        if (now - started_ >= limitMs) return finish(hid, State::Timeout);
        const auto link = hid.link();
        if (link == HidLink::Lost || (link != HidLink::Ready && state_ != State::Pairing))
            return finish(hid, State::Lost);

        const unsigned remaining = (limitMs - (now - started_) + 999) / 1000;
        bool redraw = seconds_ != remaining;
        seconds_ = remaining;
        if (state_ == State::Pairing) {
            if (link == HidLink::Ready) {
                state_ = State::Ready;
                peer_ = hid.peer();
                passkey_ = -1;
                return true; // Discard any action completed during pairing.
            }
            const int key = hid.passkey();
            redraw |= key != passkey_;
            passkey_ = key;
        } else if (ready()) {
            if (pressed == 1) {
                state_ = State::Enabled;
                sampled_ = now;
                return true;
            }
        } else {
            if (pointing() && now - sampled_ >= 250) return unavailable(hid);
            if (pressed > 0 && pressed < descriptor.count) {
                // A single user action always includes a release.
                const uint8_t button = 1u << (pressed - 1);
                if constexpr (Mouse) {
                    if (!hid.mouse(0, 0, button) || !hid.mouse(0, 0, 0))
                        return finish(hid, State::Lost);
                } else {
                    if (!hid.media(button) || !hid.media(0)) return finish(hid, State::Lost);
                }
            }
        }
        return redraw;
    }

    // Called after update, once per fresh 50 Hz sample, in screen axes.
    template<class Hid>
    bool point(uint32_t now, float x, float y, Hid& hid) {
        if (!pointing()) return false;
        if (!std::isfinite(x) || !std::isfinite(y)) return unavailable(hid);
        sampled_ = now;
        const int8_t dx = delta(x), dy = delta(y);
        if ((dx || dy) && !hid.mouse(dx, dy, 0)) return finish(hid, State::Lost);
        return false;
    }

    template<class Hid>
    bool unavailable(Hid& hid) {
        return pointing() && finish(hid, State::NoGyro);
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (active()) finish(devices.hid, State::Idle);
        state_ = State::Idle;
    }

    template<class Canvas>
    void render(Canvas& canvas, int focus) const {
        char status[32];
        if (stopping_) std::strcpy(status, "Stopping BLE");
        else if (state_ == State::Pairing && passkey_ >= 0)
            std::snprintf(status, sizeof status, "Enter %06d on host", passkey_);
        else if (ready()) std::snprintf(status, sizeof status, "Paired %04X  %us", peer_, seconds_);
        else if (active()) {
            const char* label = state_ == State::Pairing ? "Find Wolfy HID" :
                                Mouse ? "Pointing" : "Media active";
            std::snprintf(status, sizeof status, "%s  %us", label, seconds_);
        } else {
            std::strcpy(status, state_ == State::NoGyro ? "Gyro unavailable" :
                        state_ == State::Timeout ? "Timed out" :
                        state_ == State::Lost ? "BLE failed" : "Pair your computer");
        }
        ui::label(canvas, {4, 33, 232, 30}, status, 1.5f, ui::amber);
        const char* buttons[]{active() ? "Stop" : "Pair",
                              state_ != State::Enabled ? "Enable" : Mouse ? "Left" : "Play/Pause",
                              Mouse ? "Right" : "Vol -", "Vol +"};
        for (int i = 0; i < descriptor.count; ++i) {
            const bool enabled = !stopping_ && (!i || (ready() && i == 1) || state_ == State::Enabled);
            ui::tile(canvas, controls[i], focus == i);
            ui::label(canvas, controls[i], buttons[i], 1.5f, enabled ? ui::white : ui::muted);
        }
    }

private:
    static int8_t delta(float rate) {
        if (std::fabs(rate) < 5) return 0;
        if (rate > 160) return 32;
        if (rate < -160) return -32;
        return int8_t(rate / 5);
    }

    template<class Hid>
    bool finish(Hid& hid, State result) {
        state_ = result;
        passkey_ = -1;
        stopping_ = !hid.stop();
        return true;
    }

    State state_ = State::Idle;
    uint32_t started_ = 0, sampled_ = 0;
    unsigned seconds_ = 0, peer_ = 0;
    int passkey_ = -1;
    bool stopping_ = false;
};

using AirMouseApp = HidApp<true>;
using MediaApp = HidApp<false>;

} // namespace wolfy
