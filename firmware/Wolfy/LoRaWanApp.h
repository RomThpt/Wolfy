#pragma once

#include <cstdio>
#include <cstring>
#include "AppSDK.h"
#include "LoRaWan.h"
#include "ToolboxView.h"

namespace wolfy {

class LoRaWanApp {
public:
    static constexpr AppDescriptor descriptor{"LoRaWAN", layout::themes};
    enum class State { Idle, Armed, Joining, Joined, Sending };

    State state() const { return state_; }
    bool active() const { return state_ >= State::Joining; }
    bool stopping() const { return stopping_; }
    void setBattery(int percent) { percent_ = percent; }

    template<class Device>
    void retry(Device& device) {
        if (stopping_) stopping_ = !device.stop();
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radioStatus) {
        auto& link = devices.wan;
        if (stopping_) return false;
        if (state_ != State::Idle && (pressed == 0 || now - since_ >= 60000))
            return finish(link, pressed == 0 ? "Cancelled" : "Timed out");

        if (state_ == State::Joining || state_ == State::Sending) {
            const auto result = link.poll();
            if (result == WanResult::Pending) return false;
            if (result == WanResult::Storage) return finish(link, "Check counters");
            if (state_ == State::Joining && result == WanResult::Joined) {
                state_ = State::Joined;
                status_ = "Joined";
                return true; // Discard any activation on this poll.
            }
            if (state_ == State::Sending && result == WanResult::Sent)
                return finish(link, "Sent");
            return finish(link, state_ == State::Joining ? "Join failed" : "Send failed");
        }

        if (state_ == State::Idle && pressed == 0) {
            if (std::strcmp(radioStatus, "Off")) status_ = "Radio busy";
            else if (!link.enabled()) status_ = "TX locked";
            else {
                state_ = State::Armed;
                since_ = now;
                status_ = "Antenna OK";
            }
            return true;
        }
        if (state_ == State::Armed && pressed == 1) {
            if (std::strcmp(radioStatus, "Off")) return finish(link, "Radio busy");
            state_ = State::Joining;
            if (!link.join()) return finish(link, "Unavailable");
            status_ = "Joining";
            return true;
        }
        if (state_ == State::Joined && pressed == 2) {
            WanPayload payload;
            if (!payload.encode(percent_)) status_ = "No battery";
            else if (!link.ready()) status_ = "Wait for slot";
            else if (!link.send(payload)) return finish(link, "Send failed");
            else {
                state_ = State::Sending;
                status_ = "Sending";
            }
            return true;
        }
        return false;
    }

    template<class Devices>
    void leave(Devices& devices) {
        finish(devices.wan, "Confirm antenna");
    }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        char sample[24] = "Battery unknown";
        if (percent_ >= 0 && percent_ <= 100)
            std::snprintf(sample, sizeof sample, "Battery %d%%", percent_);
        ui::label(c, {4, 36, 162, 20}, "EU868 OTAA", 1.5f, ui::muted);
        ui::label(c, {4, 57, 162, 27}, stopping_ ? "Stopping" : status_, 1.5f, ui::amber);
        ui::label(c, {4, 86, 162, 20}, sample, 1.5f);
        ui::label(c, {4, 108, 162, 20}, "Private network", 1, ui::muted);
        const char* labels[]{state_ == State::Idle ? "Ant OK" : "Cancel", "Join", "Send"};
        const bool enabled[]{true, state_ == State::Armed, state_ == State::Joined};
        for (int i = 0; i < 3; ++i) {
            ui::tile(c, layout::themes[i], focus == i);
            ui::label(c, layout::themes[i], labels[i], 1.5f,
                      enabled[i] && !stopping_ ? ui::white : ui::muted);
        }
    }

private:
    template<class Device>
    bool finish(Device& link, const char* reason) {
        if (active()) stopping_ = !link.stop();
        state_ = State::Idle;
        status_ = reason;
        return true;
    }

    State state_ = State::Idle;
    bool stopping_ = false;
    uint32_t since_ = 0;
    int percent_ = -1;
    const char* status_ = "Confirm antenna";
};

} // namespace wolfy
