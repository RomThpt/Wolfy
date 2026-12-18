#pragma once

#include <iterator>
#include "AppSDK.h"
#include "Mesh.h"
#include "ToolboxView.h"

namespace wolfy {

class MeshApp {
    static constexpr Rect controls[]{
        {4, 97, 55, 34}, {63, 97, 55, 34}, {122, 97, 55, 34}, {181, 97, 55, 34}
    };
    static constexpr const char* phrases[]{"Ready", "On my way", "Wait here", "Meet at base", "OK"};

public:
    static constexpr AppDescriptor descriptor{"Mesh", controls};
    MeshRole role() const { return role_; }
    void setDemoRoute(bool demo) {
        if (demo != demoRoute_) status_ = demo ? "Local demo" : "Confirm antenna";
        demoRoute_ = demo;
    }
    bool active() const { return active_; }
    bool live() const { return active_ && role_ != MeshRole::Demo; }
    bool stopping() const { return stopping_; }

    template<class Device>
    void retry(Device& link) {
        if (stopping_) stopping_ = !link.stop();
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radioStatus) {
        auto& link = devices.mesh;
        if (stopping_) return false;
        if (role_ == MeshRole::Locked) {
            if (pressed != 0 && pressed != 1) return false;
            if (std::strcmp(radioStatus, "Off")) status_ = "Radio busy";
            else if (pressed == 1) {
                since_ = now;
                role_ = MeshRole::Demo;
                active_ = true;
                status_ = "Demo ready";
            } else {
                since_ = now;
                role_ = link.arm();
                status_ = role_ == MeshRole::Locked ? "Mesh locked" :
                          role_ == MeshRole::Relay ? "Forward for owned pair?" : "Start endpoint?";
            }
            return true;
        }
        if (now - since_ >= 60000 || pressed == 0)
            return stop(link, pressed == 0 ? "Stopped" : "Timed out");
        if (role_ == MeshRole::Demo) {
            if (pressed == 2) phrase_ = (phrase_ + 1) % std::size(phrases);
            else if (pressed == 3) {
                if (!link.demo(phrases[phrase_], inbox_)) return stop(link, "Demo unavailable");
                status_ = "Demo: A > relay > B";
            } else return false;
            return true;
        }
        if (!active_) {
            if (pressed != 1) return false;
            if (std::strcmp(radioStatus, "Off") || !link.start()) return stop(link, "Unavailable");
            active_ = true;
            status_ = role_ == MeshRole::Relay ? "Relay listening" : "Endpoint listening";
            return true;
        }

        const bool cooling = sent_ && now - lastTx_ < 60000;
        const bool relay = role_ == MeshRole::Relay;
        if (relay && cooling) return false;
        const auto result = link.receive(inbox_);
        if (result == MeshResult::Error) return stop(link, "Link failed");
        if (result == MeshResult::Forwarded || result == MeshResult::TxFailed) {
            lastTx_ = now;
            sent_ = true;
            if (result == MeshResult::TxFailed) return stop(link, "Send failed");
            status_ = "Forwarded";
            return true;
        }
        if (result == MeshResult::Received) status_ = "Received";
        if (!relay && pressed == 2) {
            phrase_ = (phrase_ + 1) % std::size(phrases);
            return true;
        }
        if (!relay && pressed == 3) {
            if (cooling) status_ = "Wait 60 s";
            else {
                lastTx_ = now;
                sent_ = true;
                if (!link.send(phrases[phrase_])) return stop(link, "Send failed");
                status_ = "Sent";
            }
            return true;
        }
        return result == MeshResult::Received;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (role_ != MeshRole::Locked) stop(devices.mesh, "");
        status_ = demoRoute_ ? "Local demo" : "Confirm antenna";
    }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        const bool armed = role_ != MeshRole::Locked;
        const bool relay = role_ == MeshRole::Relay;
        const bool demo = role_ == MeshRole::Demo;
        const bool endpoint = active_ && !relay;
        ui::label(c, {4, 34, 232, 19}, stopping_ ? "Stopping" : status_, 1.5f, ui::amber);
        if (!armed) {
            ui::label(c, {4, 54, 232, 18}, demoRoute_ ? "Radio off" : "Owned nodes only", 1, ui::muted);
            ui::tile(c, layout::sessionStart[0], focus == 0);
            ui::label(c, layout::sessionStart[0], demoRoute_ ? "Start demo" : "Ant OK", 2);
            return;
        }
        ui::label(c, {4, 54, 232, 18}, endpoint ? (*inbox_ ? inbox_ : demo ? "Radio off" : "No messages") :
                  relay ? "Encrypted relay" : "Owned nodes only", 1, ui::muted);
        ui::label(c, {4, 74, 232, 19}, endpoint ? phrases[phrase_] : "2 relays max", 1.5f);
        const char* labels[]{"Stop", demo ? "Demo" : relay ? "Relay" : "Start",
                             "Phrase", "Send"};
        const bool enabled[]{true, !active_, endpoint, endpoint};
        for (int i = 0; i < 4; ++i) {
            ui::tile(c, controls[i], focus == i);
            ui::label(c, controls[i], labels[i], 1.25f,
                      enabled[i] && !stopping_ ? ui::white : ui::muted);
        }
    }

private:
    template<class Device>
    bool stop(Device& link, const char* reason) {
        stopping_ = role_ != MeshRole::Demo && !link.stop();
        active_ = false;
        role_ = MeshRole::Locked;
        std::memset(inbox_, 0, sizeof inbox_);
        phrase_ = 0;
        status_ = reason;
        return true;
    }

    bool demoRoute_ = false;
    MeshRole role_ = MeshRole::Locked;
    bool active_ = false, stopping_ = false, sent_ = false;
    uint32_t since_ = 0, lastTx_ = 0;
    size_t phrase_ = 0;
    ChatText inbox_{};
    const char* status_ = "Confirm antenna";
};

} // namespace wolfy
