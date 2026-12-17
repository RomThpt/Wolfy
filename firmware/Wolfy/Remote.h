#pragma once

#include <stdint.h>
#include "Navigation.h"

namespace wolfy {

// Keep strings in static storage. Mark verified only after checking all four
// commands on the named appliance. Zero can be a valid address or command.
struct RemoteProfile {
    const char* model = "";
    const char* protocol = "";
    uint32_t address = 0;
    uint32_t power = 0;
    uint32_t mute = 0;
    uint32_t volumeDown = 0;
    uint32_t volumeUp = 0;
    bool verified = false;
};

class Remote {
public:
    Remote() = default;
    explicit Remote(RemoteProfile profile) : profile_(profile) {}

    bool configured() const {
        return profile_.verified && profile_.model && *profile_.model &&
               profile_.protocol && *profile_.protocol;
    }

    const char* model() const { return configured() ? profile_.model : ""; }

    const char* status() const {
        if (!configured()) return "No remote configured";
        if (feedback_ == Feedback::Sent) return "Sent";
        if (feedback_ == Feedback::Failed) return "Send failed";
        return "";
    }

    void reset() { feedback_ = Feedback::Idle; }

    // Pass each Navigation result once, including idle polls. A true return
    // from send() confirms only that the local transmitter sent the command.
    template <typename Sender>
    void update(uint32_t nowMs, Action action, Sender& sender) {
        if (!configured()) return;
        if (nowMs - feedbackStart_ >= 1000) reset();

        uint32_t command;
        switch (action) {
        case Action::Power: command = profile_.power; break;
        case Action::Mute: command = profile_.mute; break;
        case Action::VolumeDown: command = profile_.volumeDown; break;
        case Action::VolumeUp: command = profile_.volumeUp; break;
        default: return;
        }

        const bool sent = sender.send(profile_.protocol, profile_.address, command);
        feedback_ = sent ? Feedback::Sent : Feedback::Failed;
        feedbackStart_ = nowMs;
    }

private:
    enum class Feedback { Idle, Sent, Failed };
    RemoteProfile profile_;
    Feedback feedback_ = Feedback::Idle;
    uint32_t feedbackStart_ = 0;
};

} // namespace wolfy
