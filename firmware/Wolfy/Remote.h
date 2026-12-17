#pragma once

#include "IrProfiles.h"
#include "Navigation.h"

namespace wolfy {

class Remote {
public:
    constexpr Remote(NecTv tv = tvProfile, ClimateProfile ac = climateProfile)
        : tv_(tv), ac_(ac), tvReady_(tv.ready()), acReady_(ac.ready()) {}

    bool climate() const { return climate_; }
    bool configured() const { return climate_ ? acReady_ : tvReady_; }
    const char* model() const { return configured() ? (climate_ ? ac_.model : tv_.model) : ""; }

    const char* status() const {
        if (!configured()) return "No remote configured";
        if (feedback_ == Feedback::Sent) return "Sent";
        if (feedback_ == Feedback::Failed) return "Send failed";
        return "";
    }

    void reset() {
        feedback_ = Feedback::Idle;
        climate_ = false;
    }

    template <typename Sender>
    void update(uint32_t nowMs, Action action, Sender& sender) {
        if (action == Action::NextProfile) {
            climate_ = !climate_;
            feedback_ = Feedback::Idle;
            return;
        }
        if (!configured()) return;
        if (nowMs - feedbackStart_ >= 1000) feedback_ = Feedback::Idle;

        bool sent;
        switch (action) {
        case Action::Power: sent = transmit(sender, tv_.power, ac_.off); break;
        case Action::Mute: sent = transmit(sender, tv_.mute, ac_.fanOnly); break;
        case Action::VolumeDown: sent = transmit(sender, tv_.volumeDown, ac_.cool22); break;
        case Action::VolumeUp: sent = transmit(sender, tv_.volumeUp, ac_.cool24); break;
        default: return;
        }
        feedback_ = sent ? Feedback::Sent : Feedback::Failed;
        feedbackStart_ = nowMs;
    }

private:
    // The sender consumes one whole frame synchronously. Success only
    // confirms local transmission, never an appliance acknowledgement.
    template<class Sender>
    bool transmit(Sender& sender, uint16_t command, IrFrame capture) const {
        if (climate_) return sender.send(capture);

        const uint8_t bytes[]{uint8_t(tv_.address), uint8_t(~tv_.address),
                              uint8_t(command), uint8_t(~command)};
        IrPulse frame[34]{{9000, 4500}};
        size_t index = 1;
        for (auto byte : bytes)
            for (int bit = 0; bit < 8; ++bit)
                frame[index++] = {560, uint16_t(byte & (1 << bit) ? 1690 : 560)};
        frame[index] = {560, 32767};
        return sender.send(IrFrame{frame});
    }

    enum class Feedback { Idle, Sent, Failed };
    NecTv tv_;
    ClimateProfile ac_;
    bool tvReady_, acReady_;
    bool climate_ = false;
    Feedback feedback_ = Feedback::Idle;
    uint32_t feedbackStart_ = 0;
};

} // namespace wolfy
