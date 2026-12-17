#pragma once

#include "AppSDK.h"
#include "HomeSerial.h"
#include "ToolboxView.h"

namespace wolfy {

class HomeApp {
    static constexpr Rect controls[]{{4, 94, 76, 37}, {84, 94, 74, 37}, {162, 94, 74, 37}};

public:
    static constexpr AppDescriptor descriptor{"Home", controls};
    bool active() const { return pending_ >= 0; }
    bool ready() const { return reading_.lamp != '-'; }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radio) {
        auto& usb = devices.home;
        if (active()) {
            if (pressed == 0 || now - since_ >= 6000) {
                usb.cancel();
                return clear(pressed == 0 ? "Cancelled" : "Bridge timeout");
            }
            const auto result = usb.poll(reading_);
            if (result == HomeResult::Waiting) return false;
            usb.cancel();
            if (result == HomeResult::Invalid) return clear("USB error");
            const bool mismatch = (pending_ == 1 && reading_.lamp != '1') ||
                                  (pending_ == 2 && reading_.lamp != '0');
            message_ = mismatch ? "Not confirmed" : "Hub reading";
            pending_ = -1;
            since_ = now;
            return true;
        }
        if (reading_.profile && now - since_ >= 10000) return clear("Read again");
        if (pressed < 0 || pressed > 2 || std::strcmp(radio, "Off") || (pressed && !ready()))
            return false;
        if (!usb.start(pressed, reading_)) return clear("USB unavailable");
        reading_ = {};
        since_ = now;
        pending_ = pressed;
        message_ = pressed ? "Checking result..." : "Reading...";
        return true;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (active()) devices.home.cancel();
        *this = {};
    }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        if (reading_.profile) {
            const char* name = reading_.profile == 'H' ? "Home" : reading_.profile == 'Z' ? "Zigbee" : "Thread";
            const char* state = !ready() ? "N/A" : reading_.lamp == '1' ? "ON" : "OFF";
            char text[32];
            std::snprintf(text, sizeof text, "%s   Light %s", name, state);
            ui::label(c, {4, 33, 232, 21}, text, 2, ready() ? ui::mint : ui::amber);
            std::snprintf(text, sizeof text, "Sensor  %s", reading_.sensor);
            ui::label(c, {4, 54, 232, 20}, text, 1.5f);
            ui::label(c, {4, 74, 232, 16}, message_, 1.25f, ui::muted);
        } else {
            ui::label(c, {4, 34, 232, 28}, message_, 1.5f, ui::amber);
            ui::label(c, {4, 62, 232, 24}, "USB bridge on Mac", 1.5f);
        }
        const char* labels[]{active() ? "Cancel" : "Read", "On", "Off"};
        for (int i = 0; i < descriptor.count; ++i) {
            ui::tile(c, controls[i], i == focus);
            ui::label(c, controls[i], labels[i], 1.5f, i == 0 || ready() ? ui::white : ui::muted);
        }
    }

private:
    bool clear(const char* message) {
        *this = {};
        message_ = message;
        return true;
    }

    const char* message_ = "Select Read";
    HomeReading reading_;
    int pending_ = -1;
    uint32_t since_ = 0;
};

} // namespace wolfy
