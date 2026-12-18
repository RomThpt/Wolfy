#pragma once

#include <cstdio>
#include <iterator>
#include "AppSDK.h"
#include "ToolboxView.h"
#include "Walkie.h"

namespace wolfy {

class WalkieApp {
    static constexpr Rect shortcuts[]{
        {4, 53, 113, 37}, {123, 53, 113, 37}, {4, 94, 113, 37}, {123, 94, 113, 37}
    };
    static constexpr Rect controls[]{
        {4, 75, 55, 27}, {63, 75, 55, 27}, {122, 75, 55, 27}, {181, 75, 55, 27},
        {4, 105, 55, 27}, {63, 105, 55, 27}, {122, 105, 55, 27}, {181, 105, 55, 27}
    };
    static constexpr const char* phrases[]{"Ready", "On my way", "Wait here", "Meet at base", "OK"};
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789.?!";
    static constexpr size_t letters = sizeof alphabet - 1;

public:
    static constexpr AppDescriptor descriptor{"Walkie", shortcuts};
    static constexpr AppDescriptor demoDescriptor{"Walkie", controls};
    static constexpr int demoControl = 3;
    static_assert(demoDescriptor.valid());
    bool active() const { return active_; }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radioStatus) {
        auto& link = devices.walkie;
        if (active_ && (now - started_ >= 60000 || pressed == 0)) {
            const bool timeout = now - started_ >= 60000;
            leave(devices);
            status_ = timeout ? "Timed out" : "Stopped";
            return true;
        }
        if (!active_) {
            if (pressed != demoControl) return false;
            if (std::strcmp(radioStatus, "Off") || !link.start()) {
                status_ = "Unavailable";
                return true;
            }
            active_ = true;
            started_ = now;
            resetDraft();
            return true;
        }
        if (pressed < 1 || pressed >= int(std::size(controls))) return false;
        status_ = "Demo";
        switch (pressed) {
        case 1:
            side_ = !side_;
            std::snprintf(inbox_, sizeof inbox_, "%s", link.inbox(side_));
            resetDraft();
            break;
        case 2:
            phrase_ = (phrase_ + 1) % std::size(phrases);
            std::snprintf(text_, sizeof text_, "%s", phrases[phrase_]);
            break;
        case 3:
            status_ = link.send(side_, text_, std::strlen(text_)) ? "Sent locally" : "Check text";
            break;
        case 4: letter_ = (letter_ + letters - 1) % letters; break;
        case 5: letter_ = (letter_ + 1) % letters; break;
        case 6: {
            const size_t count = std::strlen(text_);
            if (count < WalkiePeer::limit) {
                text_[count] = alphabet[letter_];
                text_[count + 1] = '\0';
            } else status_ = "Full";
            break;
        }
        case 7:
            if (*text_) text_[std::strlen(text_) - 1] = '\0';
            break;
        }
        return true;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (active_) devices.walkie.stop();
        *this = {};
    }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        if (!active_) {
            const char* labels[]{"Meshtastic", "Private Chat", "Radio Settings", "Local Demo"};
            if (*status_) ui::label(c, {4, 33, 232, 18}, status_, 1.5f, ui::amber);
            for (int i = 0; i < descriptor.count; ++i) {
                ui::tile(c, shortcuts[i], i == focus);
                ui::label(c, shortcuts[i], labels[i], i == 2 ? 1 : 1.5f);
            }
            return;
        }
        char title[40], add[8];
        std::snprintf(title, sizeof title, "%s  %s  RF locked", side_ ? "B > A" : "A > B", status_);
        ui::label(c, {4, 33, 232, 12}, title, 1, ui::amber);
        ui::label(c, {4, 46, 26, 13}, "In", 1, ui::muted);
        ui::label(c, {30, 46, 206, 13}, *inbox_ ? inbox_ : "-", 1.5f);
        ui::label(c, {4, 60, 26, 13}, "Out", 1, ui::muted);
        ui::label(c, {30, 60, 206, 13}, *text_ ? text_ : "-", 1.5f);
        std::snprintf(add, sizeof add, "Add %c", alphabet[letter_]);
        const char* names[]{"Stop", "Swap", "Phrase", "Send",
                            "Prev", "Next", alphabet[letter_] == ' ' ? "Space" : add, "Del"};
        for (int i = 0; i < int(std::size(controls)); ++i) {
            ui::tile(c, controls[i], i == focus);
            ui::label(c, controls[i], names[i], std::strlen(names[i]) > 5 ? 1 : 1.5f);
        }
    }

private:
    void resetDraft() {
        status_ = "Demo";
        letter_ = phrase_ = 0;
        std::snprintf(text_, sizeof text_, "%s", phrases[0]);
    }

    bool side_ = false, active_ = false;
    uint32_t started_ = 0;
    size_t phrase_ = 0, letter_ = 0;
    char text_[WalkiePeer::limit + 1]{}, inbox_[WalkiePeer::limit + 1]{};
    const char* status_ = "";
};

} // namespace wolfy
