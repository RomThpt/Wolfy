#pragma once

#include <cstdio>
#include <cstring>
#include "AppSDK.h"
#include "Fsk.h"
#include "ToolboxView.h"

namespace wolfy {

class FskApp {
    static constexpr Rect controls[]{
        {4, 70, 75, 29}, {83, 70, 74, 29}, {161, 70, 75, 29},
        {4, 102, 75, 29}, {83, 102, 74, 29}, {161, 102, 75, 29}
    };

public:
    static constexpr AppDescriptor descriptor{"FSK", controls};
    FskApp() = default;
    explicit FskApp(FskPolicy policy) : policy_(policy) {}
    bool active() const { return active_; }
    bool stopping() const { return stopping_; }
    bool antenna() const { return antenna_; }
    uint16_t received() const { return received_; }
    uint8_t value() const { return inbox_; }

    template<class Device>
    void retry(Device& device) {
        if (stopping_) stopping_ = !device.stop();
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radioStatus) {
        auto& link = devices.fsk;
        if (stopping_) return false;
        if (!active_) {
            if (pressed == 1) sideB_ = !sideB_;
            else if (pressed == 2) pair_ = pair_ % 16 + 1;
            else if (pressed == 0) {
                if (std::strcmp(radioStatus, "Off")) {
                    status_ = "Radio busy";
                    return true;
                }
                if (!link.start()) return stop(link, "Unavailable");
                started_ = now;
                active_ = true;
                status_ = "Listening";
            } else return false;
            return true;
        }

        if (now - started_ >= 60000) return stop(link, "Timed out");
        if (pressed == 0) return stop(link, "Stopped");

        FskPacket packet;
        const auto result = link.read(packet);
        if (result == FskRead::Error) return stop(link, "Read failed");
        bool changed = false;
        if (result == FskRead::Received && packet.accepts(pair_, sideB_, received_)) {
            received_ = packet.sequence();
            inbox_ = packet.value();
            status_ = "Received";
            changed = true;
        }

        if (pressed == 3) ++outbox_;
        else if (pressed == 4 && policy_.permits(true)) antenna_ = !antenna_;
        else if (pressed == 5 && policy_.permits(antenna_)) {
            // Reserve the interval before sending, including on partial failure.
            if (sent_ && now - lastTx_ < 60000) status_ = "Wait 60 s";
            else if (sent_ == UINT16_MAX) status_ = "Limit";
            else {
                lastTx_ = now;
                const auto outgoing = FskPacket::make(pair_, sideB_, ++sent_, outbox_);
                if (!link.send(outgoing, antenna_)) return stop(link, "TX failed");
                status_ = "Sent";
            }
        } else return changed;
        return true;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (active_) stop(devices.fsk, "");
        status_ = "Attach antenna";
    }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        char status[40], data[40], pair[12], inbox[8] = "-";
        std::snprintf(status, sizeof status, "%s  %s", stopping_ ? "Stopping" : status_,
                      policy_.permits(antenna_) ? "EU868" : "TX locked");
        std::snprintf(pair, sizeof pair, "Pair %u", unsigned(pair_));
        if (received_) std::snprintf(inbox, sizeof inbox, "%u", unsigned(inbox_));
        std::snprintf(data, sizeof data, "In %s    Out %u", inbox, unsigned(outbox_));
        ui::label(c, {4, 33, 232, 16}, status, 1, ui::amber);
        ui::label(c, {4, 49, 232, 19}, data, 1.5f);
        const char* labels[]{active_ ? "Stop" : "Listen", sideB_ ? "B > A" : "A > B", pair,
                             "Byte +", antenna_ ? "Ant OK" : "Ant?", "Send"};
        const bool enabled[]{true, !active_, !active_, active_, active_ && policy_.permits(true),
                             active_ && policy_.permits(antenna_)};
        for (int i = 0; i < 6; ++i) {
            ui::tile(c, controls[i], focus == i);
            ui::label(c, controls[i], labels[i], 1.5f,
                      enabled[i] && !stopping_ ? ui::white : ui::muted);
        }
    }

private:
    template<class Device>
    bool stop(Device& device, const char* reason) {
        active_ = antenna_ = false;
        received_ = inbox_ = outbox_ = 0;
        status_ = reason;
        stopping_ = !device.stop();
        return true;
    }

    FskPolicy policy_ = fskPolicy;
    bool active_ = false, stopping_ = false, antenna_ = false, sideB_ = false;
    uint8_t pair_ = 1, inbox_ = 0, outbox_ = 0;
    uint16_t received_ = 0, sent_ = 0;
    uint32_t started_ = 0, lastTx_ = 0;
    const char* status_ = "Attach antenna";
};

} // namespace wolfy
