#pragma once

#include <cstdio>
#include <iterator>
#include "AppSDK.h"
#include "Chat.h"
#include "ToolboxView.h"

namespace wolfy {

class ChatApp {
    static constexpr Rect controls[]{
        {4, 75, 55, 27}, {63, 75, 55, 27}, {122, 75, 55, 27}, {181, 75, 55, 27},
        {4, 105, 55, 27}, {63, 105, 55, 27}, {122, 105, 55, 27}, {181, 105, 55, 27}
    };
    static constexpr const char* phrases[]{"Ready", "On my way", "Wait here", "Meet at base", "OK"};
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789.?!";
    static constexpr size_t letters = sizeof alphabet - 1;

public:
    static constexpr AppDescriptor descriptor{"LoRa Chat", controls};
    void setDemoRoute(bool demo) {
        if (demo != demoRoute_) status_ = demo ? "Local demo" : "Attach LoRa antenna";
        demoRoute_ = demo;
    }
    bool active() const { return active_; }
    bool live() const { return active_ && !demo_; }
    bool stopping() const { return stopping_; }
    bool antenna() const { return antenna_; }
    const char* inbox() const { return messages_[side_]; }

    template<class Device>
    void retry(Device& link) {
        if (stopping_) stopping_ = !link.stop();
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radioStatus) {
        auto& link = devices.chat;
        if (stopping_) return false;
        txEnabled_ = link.transmitEnabled();
        if (!active_) {
            if (pressed != 0 && pressed != 1) return false;
            if (std::strcmp(radioStatus, "Off")) {
                status_ = "Radio busy";
                return true;
            }
            demo_ = pressed == 0;
            if (const char* error = link.start(demo_)) return stop(link, error);
            active_ = true;
            started_ = now;
            resetDraft();
            return true;
        }
        if (now - started_ >= 60000) return stop(link, "Timed out");
        if (pressed == (demo_ ? 0 : 1)) return stop(link, "Stopped");

        const auto result = demo_ ? ChatRead::Idle : link.receive(messages_[0]);
        if (result == ChatRead::Error) return stop(link, "Read failed");
        if (result == ChatRead::Received) status_ = "Received";
        const size_t count = std::strlen(text_);
        switch (pressed) {
        case 0:
            if (txEnabled_) antenna_ = !antenna_;
            break;
        case 1:
            side_ = !side_;
            resetDraft();
            break;
        case 2:
            phrase_ = (phrase_ + 1) % std::size(phrases);
            std::snprintf(text_, sizeof text_, "%s", phrases[phrase_]);
            break;
        case 3:
            if (!*text_ || !text_[std::strspn(text_, " ")]) status_ = "Check text";
            else if (demo_) {
                if (!link.local(side_, text_, messages_[!side_])) return stop(link, "Demo failed");
                status_ = "Sent locally";
            } else if (!(txEnabled_ && antenna_)) status_ = txEnabled_ ? "Confirm antenna" : "Listening";
            else if (sent_ && now - lastTx_ < 60000) status_ = "Wait 60 s";
            else {
                sent_ = true;
                lastTx_ = now;
                if (!link.send(text_, antenna_)) return stop(link, "Send failed");
                status_ = "Sent";
            }
            break;
        case 4: letter_ = (letter_ + letters - 1) % letters; break;
        case 5: letter_ = (letter_ + 1) % letters; break;
        case 6:
            if (count + 1 < sizeof text_) {
                text_[count] = alphabet[letter_];
                text_[count + 1] = 0;
            } else status_ = "Full";
            break;
        case 7: if (count) text_[count - 1] = 0; break;
        default: return result == ChatRead::Received;
        }
        return true;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (active_) stop(devices.chat, "");
        status_ = demoRoute_ ? "Local demo" : "Attach LoRa antenna";
    }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        char title[40], add[8];
        if (active_) {
            const char* mode = demo_ ? (side_ ? "Demo B > A" : "Demo A > B") :
                               (txEnabled_ && antenna_) ? "EU868" : "TX locked";
            std::snprintf(title, sizeof title, "%s  %s", mode, status_);
            ui::label(c, {4, 33, 232, 12}, title, 1, ui::amber);
            ui::label(c, {4, 46, 26, 13}, "In", 1, ui::muted);
            ui::label(c, {30, 46, 206, 13}, *inbox() ? inbox() : "-", 1);
            ui::label(c, {4, 60, 26, 13}, "Out", 1, ui::muted);
            ui::label(c, {30, 60, 206, 13}, *text_ ? text_ : "-", 1);
        } else {
            ui::label(c, {4, 33, 232, 20}, stopping_ ? "Stopping..." : status_, 1.5f, ui::amber);
            ui::label(c, {4, 53, 232, 20}, demoRoute_ ? "Radio off" : txEnabled_ ? "EU868" : "LoRa TX locked", 1.5f);
            ui::tile(c, layout::sessionStart[0], focus == 0);
            ui::label(c, layout::sessionStart[0], demoRoute_ ? "Start demo" : "Listen", 2);
            return;
        }
        std::snprintf(add, sizeof add, "Add %c", alphabet[letter_]);
        const char* names[]{demo_ ? "Stop" : antenna_ ? "Ant OK" : "Ant?",
                            demo_ ? "Swap" : "Stop", "Phrase", "Send",
                            "Prev", "Next", alphabet[letter_] == ' ' ? "Space" : add, "Del"};
        for (int i = 0; i < descriptor.count; ++i) {
            const bool enabled = !stopping_ &&
                (!live() || ((i != 0 || txEnabled_) && (i != 3 || (txEnabled_ && antenna_))));
            ui::tile(c, controls[i], focus == i);
            ui::label(c, controls[i], names[i], std::strlen(names[i]) > 5 ? 1 : 1.5f,
                      enabled ? ui::white : ui::muted);
        }
    }

private:
    template<class Device>
    bool stop(Device& link, const char* status) {
        stopping_ = !link.stop();
        active_ = demo_ = side_ = antenna_ = false;
        std::memset(messages_, 0, sizeof messages_);
        std::memset(text_, 0, sizeof text_);
        letter_ = phrase_ = 0;
        status_ = status;
        return true;
    }

    void resetDraft() {
        status_ = demo_ ? "Local only" : "Listening";
        letter_ = phrase_ = 0;
        std::snprintf(text_, sizeof text_, "%s", phrases[0]);
    }

    bool demoRoute_ = false;
    bool txEnabled_ = false;
    bool active_ = false, demo_ = false, stopping_ = false, antenna_ = false;
    bool side_ = false, sent_ = false;
    uint32_t started_ = 0, lastTx_ = 0;
    size_t phrase_ = 0, letter_ = 0;
    ChatText messages_[2]{}, text_{};
    const char* status_ = "Attach LoRa antenna";
};

} // namespace wolfy
