#pragma once

#include <cstdio>
#include <cstring>
#include <iterator>
#include "AppSDK.h"
#include "Meshtastic.h"
#include "ToolboxView.h"

namespace wolfy {

class MeshtasticApp {
    static constexpr Rect controls[]{
        {4, 75, 55, 27}, {63, 75, 55, 27}, {122, 75, 55, 27}, {181, 75, 55, 27},
        {4, 105, 55, 27}, {63, 105, 55, 27}, {122, 105, 55, 27}, {181, 105, 55, 27}
    };
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789.?!";
    static constexpr size_t letters = sizeof alphabet - 1;
    static constexpr const char* phrases[]{"Ready", "On my way", "Wait here", "Meet at base", "OK"};

public:
    static constexpr AppDescriptor descriptor{"Meshtastic", controls};
    bool active() const { return active_; }
    bool sending() const { return sending_; }
    bool stopping() const { return stopping_; }

    template<class Device>
    void retry(Device& device) {
        if (stopping_) stopping_ = !device.stop();
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char* radioStatus) {
        auto& link = devices.meshtastic;
        if (stopping_) return false;
        if (!active_) {
            if (pressed != 0) return false;
            if (std::strcmp(radioStatus, "Off")) status_ = "Radio busy";
            else if (!link.canListen()) status_ = "Set France and antenna";
            else if (!link.start()) return stop(link, "Start failed");
            else {
                active_ = true;
                started_ = now;
                txAllowed_ = link.canSend();
                status_ = txAllowed_ ? "Listening" : "TX locked";
            }
            return true;
        }
        if (pressed == 0) return stop(link, "Stopped");
        if (now - started_ >= 60000) return stop(link, "Timed out");
        const auto result = link.poll(inbox_);
        if (result == MeshtasticEvent::Error) return stop(link, sending_ ? "Send failed" : "Read failed");
        if (result == MeshtasticEvent::Sent) {
            sending_ = false;
            status_ = "Sent";
            return true;
        }
        if (result == MeshtasticEvent::Received) {
            inboxOffset_ = 0;
            status_ = "Received";
        }
        // Never queue a second transmission or a draft edit during TX.
        if (sending_) return false;

        const size_t count = std::strlen(draft_);
        switch (pressed) {
        case 1:
            if (inboxOffset_ + MeshtasticFrame::draftLimit < std::strlen(inbox_.text))
                inboxOffset_ += MeshtasticFrame::draftLimit;
            else inboxOffset_ = 0;
            break;
        case 2:
            std::strcpy(draft_, phrases[phrase_]);
            phrase_ = (phrase_ + 1) % std::size(phrases);
            break;
        case 3:
            if (!txAllowed_) status_ = "TX locked";
            else if (!draft_[std::strspn(draft_, " ")]) status_ = "Check text";
            else {
                switch (link.send(draft_)) {
                case MeshtasticSend::Error: return stop(link, "Send failed");
                case MeshtasticSend::Airtime: status_ = "Airtime limit"; break;
                case MeshtasticSend::Locked:
                    txAllowed_ = false;
                    status_ = "TX locked";
                    break;
                case MeshtasticSend::Started:
                    sending_ = true;
                    status_ = "Sending";
                    break;
                }
            }
            break;
        case 4: letter_ = (letter_ + letters - 1) % letters; break;
        case 5: letter_ = (letter_ + 1) % letters; break;
        case 6:
            if (count < MeshtasticFrame::draftLimit) {
                draft_[count] = alphabet[letter_];
                draft_[count + 1] = 0;
            } else status_ = "Draft full";
            break;
        case 7: if (count) draft_[count - 1] = 0; break;
        default: return result == MeshtasticEvent::Received;
        }
        return true;
    }

    template<class Devices>
    void leave(Devices& devices) {
        if (active_) stop(devices.meshtastic, "");
        status_ = "Open Radio Settings";
    }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        char title[40], add[8], page[MeshtasticFrame::draftLimit + 1];
        const char* status = stopping_ ? "Stopping" : status_;
        if (active_) {
            std::snprintf(title, sizeof title, "Public LongFast  %s", status);
            std::snprintf(page, sizeof page, "%.*s", int(MeshtasticFrame::draftLimit), inbox_.text + inboxOffset_);
            ui::label(c, {4, 33, 232, 12}, title, 1, ui::amber);
            ui::label(c, {4, 46, 26, 13}, "In", 1, ui::muted);
            ui::label(c, {30, 46, 206, 13}, *page ? page : "-", 1);
            ui::label(c, {4, 60, 26, 13}, "Out", 1, ui::muted);
            ui::label(c, {30, 60, 206, 13}, *draft_ ? draft_ : "-", 1);
        } else {
            ui::label(c, {4, 33, 232, 20}, "Public text  EU868 LongFast", 1, ui::amber);
            ui::label(c, {4, 54, 232, 18}, status, 1.5f);
        }
        std::snprintf(add, sizeof add, "Add %c", alphabet[letter_]);
        const char* labels[]{active_ ? "Stop" : "Listen", "More", "Phrase", "Send",
                             "Prev", "Next", alphabet[letter_] == ' ' ? "Space" : add, "Del"};
        for (size_t i = 0; i < std::size(controls); ++i) {
            const bool enabled = !stopping_ && (i == 0 || (active_ && !sending_ &&
                (i != 1 || std::strlen(inbox_.text) > MeshtasticFrame::draftLimit) && (i != 3 || txAllowed_)));
            ui::tile(c, controls[i], focus == int(i));
            ui::label(c, controls[i], labels[i], 1, enabled ? ui::white : ui::muted);
        }
    }

private:
    template<class Device>
    bool stop(Device& link, const char* status) {
        stopping_ = !link.stop();
        active_ = sending_ = txAllowed_ = false;
        inbox_ = {};
        inboxOffset_ = letter_ = phrase_ = 0;
        std::memset(draft_, 0, sizeof draft_);
        status_ = status;
        return true;
    }

    MeshtasticText inbox_;
    char draft_[MeshtasticFrame::draftLimit + 1]{};
    size_t inboxOffset_ = 0, letter_ = 0, phrase_ = 0;
    uint32_t started_ = 0;
    bool active_ = false, sending_ = false, stopping_ = false, txAllowed_ = false;
    const char* status_ = "Open Radio Settings";
};

} // namespace wolfy
