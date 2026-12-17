#pragma once

#include <cstdio>
#include "AppSDK.h"
#include "ConfigSerial.h"
#include "ToolboxView.h"

namespace wolfy {

class LibraryApp {
    static constexpr Rect controls[]{
        {4, 56, 232, 23}, {4, 81, 232, 23},
        {4, 106, 113, 26}, {123, 106, 113, 26}
    };

public:
    static constexpr AppDescriptor descriptor{"Library", controls};

    bool active() const { return active_; }
    bool reviewing() const { return review_; }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radio) {
        auto& usb = devices.config;
        if (active_) {
            if (now - started_ >= 30000) return finish(usb, "Timed out");
            if (pressed == 2) return finish(usb, "Cancelled");
            if (review_) {
                if (pressed != 3) return false;
                return finish(usb, usb.apply() ? "Settings applied" : "Restore failed");
            }
            switch (usb.poll()) {
            case ConfigState::Waiting: return false;
            case ConfigState::Review:
                review_ = true;
                status_ = "Restore settings?";
                return true;
            case ConfigState::Exported: return finish(usb, "Settings sent");
            case ConfigState::Failed: return finish(usb, "USB failed");
            }
        }
        if (std::strcmp(radio, "Off")) return false;
        if (!loaded_) {
            for (int i = 0; i < 2; ++i) {
                const auto* name = devices.themes.slotName(i);
                std::snprintf(names_[i], sizeof names_[i], "%c  %.23s", 'A' + i, name ? name : "Unavailable");
                valid_[i] = name != nullptr;
            }
            loaded_ = true;
            return true;
        }
        if (pressed == 0 || pressed == 1) {
            status_ = valid_[pressed] && devices.themes.selectSlot(pressed) ? nullptr : "Cannot select theme";
            return true;
        }
        if (pressed != 2) return false;
        if (!usb.start()) return finish(usb, "USB unavailable");
        started_ = now;
        active_ = true;
        status_ = "Settings USB ready";
        return true;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (active_) finish(devices.config, nullptr);
        *this = {};
    }

    template<class Canvas>
    void render(Canvas& canvas, int focus) const {
        ui::label(canvas, {4, 33, 232, 22}, status_ ? status_ : theme::name(), 1.5f, ui::amber);
        for (int i = 0; i < 4; ++i) {
            const bool enabled = i < 2 ? valid_[i] && !active_ : i == 2 ? loaded_ : review_;
            const char* label = i < 2 ? names_[i] : i == 2 ? (active_ ? "Cancel" : "USB") : "Confirm";
            ui::tile(canvas, controls[i], i == focus);
            ui::label(canvas, controls[i], label, i < 2 ? 1 : 1.5f, enabled ? ui::white : ui::muted);
        }
    }

private:
    template<class Device>
    bool finish(Device& usb, const char* message) {
        usb.cancel();
        active_ = review_ = false;
        status_ = message;
        return true;
    }

    char names_[2][27]{};
    bool valid_[2]{};
    bool loaded_ = false, active_ = false, review_ = false;
    const char* status_ = nullptr;
    uint32_t started_ = 0;
};

} // namespace wolfy
