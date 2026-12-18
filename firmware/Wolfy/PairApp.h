#pragma once

#include "AppSDK.h"
#include "PairSerial.h"
#include "ToolboxView.h"

namespace wolfy {

enum class PairMode { Idle, Usb, Review, Confirmed, Remove };

class PairApp {
    static constexpr Rect controls[]{{4, 94, 76, 37}, {84, 94, 74, 37}, {162, 94, 74, 37}};

public:
    static constexpr AppDescriptor descriptor{"Radio Pair", controls};

    PairMode mode() const { return mode_; }
    bool usbActive() const { return mode_ != PairMode::Idle && mode_ != PairMode::Remove; }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radio) {
        auto& usb = devices.pair;
        if (std::strcmp(radio, "Off")) {
            return mode_ != PairMode::Idle && finish(usb, "Radio busy");
        }
        if (mode_ == PairMode::Idle) {
            if (pressed == 0) {
                if (!usb.start()) return finish(usb, "USB unavailable");
                started_ = now;
                mode_ = PairMode::Usb;
                status_ = "Waiting for Mac";
                return true;
            }
            if (pressed != 1) return false;
            started_ = now;
            mode_ = PairMode::Remove;
            status_ = "Remove Chat and Mesh?";
            return true;
        }

        if (pressed == 0) return finish(usb, "Cancelled");
        if (now - started_ >= (usbActive() ? 90000u : 15000u)) return finish(usb, "Timed out");
        if (mode_ == PairMode::Remove) {
            return pressed == 2 && finish(usb, usb.remove() ? "Pairing removed" : "Removal failed");
        }

        const auto state = usb.poll();
        if (state == PairState::Failed) return finish(usb, "USB pairing cancelled");
        if (state == PairState::Approved)
            return finish(usb, usb.install() ? "Pairing saved" : "Pairing failed");
        if (state != PairState::Review) return false;
        if (mode_ != PairMode::Review) {
            mode_ = PairMode::Review;
            status_ = review(usb.role());
            return true;
        }
        if (pressed != 2) return false;
        if (!usb.confirm()) return finish(usb, "USB pairing cancelled");
        mode_ = PairMode::Confirmed;
        status_ = "Waiting for all boards";
        return true;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (usbActive()) devices.pair.cancel();
        *this = {};
    }

    template<class Canvas>
    void render(Canvas& canvas, int focus) const {
        const bool idle = mode_ == PairMode::Idle;
        const bool confirm = mode_ == PairMode::Review || mode_ == PairMode::Remove;
        ui::label(canvas, {4, 35, 232, 21}, status_, 1.5f, ui::amber);
        if (idle) ui::label(canvas, {4, 61, 232, 19}, "Pair two owned boards via Mac", 1, ui::muted);
        if (mode_ == PairMode::Review)
            ui::label(canvas, {4, 61, 232, 19}, "Replaces prior radio pairing", 1, ui::muted);
        const char* labels[]{idle ? "USB" : "Cancel", "Remove", "Confirm"};
        const bool enabled[]{true, idle, confirm};
        for (int i = 0; i < 3; ++i) {
            ui::tile(canvas, controls[i], i == focus);
            ui::label(canvas, controls[i], labels[i], 1.5f, enabled[i] ? ui::white : ui::muted);
        }
    }

private:
    static const char* review(PairRole role) {
        switch (role) {
        case PairRole::ChatA: return "Pair Chat board A?";
        case PairRole::ChatB: return "Pair Chat board B?";
        case PairRole::MeshA: return "Pair Mesh endpoint A?";
        case PairRole::MeshB: return "Pair Mesh endpoint B?";
        case PairRole::Relay: return "Pair Mesh relay?";
        default: return "Pair this board?";
        }
    }

    template<class Device>
    bool finish(Device& usb, const char* message) {
        if (usbActive()) usb.cancel();
        mode_ = PairMode::Idle;
        status_ = message;
        return true;
    }

    PairMode mode_ = PairMode::Idle;
    uint32_t started_ = 0;
    const char* status_ = "Chat and Mesh";
};

} // namespace wolfy
