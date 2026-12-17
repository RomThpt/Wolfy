#pragma once

#include <cstdio>
#include <iterator>
#include "AppSDK.h"
#include "ToolboxView.h"

namespace wolfy {

class MusicApp {
    static constexpr int steps = 8;
    static constexpr Rect controls[]{
        {4, 34, 55, 29}, {63, 34, 55, 29}, {122, 34, 55, 29}, {181, 34, 55, 29},
        {4, 67, 55, 29}, {63, 67, 55, 29}, {122, 67, 55, 29}, {181, 67, 55, 29},
        {4, 100, 57, 31}, {65, 100, 42, 31}, {194, 100, 42, 31}
    };
    struct Note { const char* name; uint16_t hz; };
    static constexpr Note notes[]{
        {"Rest", 0}, {"C5", 523}, {"D5", 587}, {"E5", 659}, {"F5", 698},
        {"G5", 784}, {"A5", 880}, {"B5", 988}, {"C6", 1047}
    };

public:
    static constexpr AppDescriptor descriptor{"Music", controls};

    bool active() const { return beat_ >= 0; }
    void setVolume(uint8_t volume) { volume_ = volume; }
    void audioFailed() {
        beat_ = -1;
        failed_ = true;
    }

    uint16_t toneHz(uint32_t now) const {
        if (!active() || !volume_) return 0;
        const auto phase = position(now);
        // Leave the last fifth silent so adjacent identical notes sound distinct.
        if (phase >= steps * 60000 || phase % 60000 >= 48000) return 0;
        return notes[melody_[phase / 60000]].hz;
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices&, const char*) {
        if (active()) {
            const int next = position(now) / 60000;
            if (pressed == steps || next >= steps) {
                beat_ = -1; // Consume Stop even on the completion poll.
                return true;
            }
            if (beat_ == next) return false;
            beat_ = next;
            return true;
        }
        if (pressed < 0 || pressed >= descriptor.count) return false;
        if (pressed < steps) {
            auto& pitch = melody_[pressed];
            pitch = (pitch + 1) % std::size(notes);
        } else if (pressed == steps && !empty()) {
            failed_ = false;
            started_ = now;
            beat_ = 0;
        } else if (pressed == steps + 1 && bpm_ > 60) bpm_ -= 10;
        else if (pressed == steps + 2 && bpm_ < 180) bpm_ += 10;
        return true;
    }

    template<class Devices>
    void leave(Devices&) {
        beat_ = -1;
        failed_ = false;
    }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        for (int i = 0; i < descriptor.count; ++i) {
            const auto r = controls[i];
            ui::tile(c, r, i == focus);
            const char* label = i < steps ? notes[melody_[i]].name :
                                i == steps ? (active() ? "Stop" : "Play") :
                                i == steps + 1 ? "-10" : "+10";
            const bool dim = i < steps ? !melody_[i] :
                             i == steps ? empty() : active() || (i == steps + 1 ? bpm_ == 60 : bpm_ == 180);
            ui::label(c, r, label, 1.5f, i == beat_ ? ui::amber : dim ? ui::muted : ui::white);
            if (i == beat_) c.fillRect(r.x + 9, r.y + 23, r.w - 18, 2, ui::amber);
        }
        char tempo[12];
        std::snprintf(tempo, sizeof tempo, "%d BPM", bpm_);
        ui::label(c, {111, 100, 79, 16}, tempo, 1.5f);
        const char* level = !volume_ ? "Muted" : volume_ == 1 ? "Low" : volume_ == 2 ? "Medium" : "High";
        ui::label(c, {111, 116, 79, 15}, failed_ ? "No buzzer" : level, 1.25f,
                  failed_ || !volume_ ? ui::amber : ui::muted);
    }

private:
    // Measure against the start to avoid accumulating rounded beat lengths.
    uint32_t position(uint32_t now) const {
        const uint32_t elapsed = now - started_;
        return elapsed >= steps * 1000 ? steps * 60000 : elapsed * bpm_;
    }
    bool empty() const {
        for (auto pitch : melody_) if (pitch) return false;
        return true;
    }

    uint8_t melody_[steps]{};
    uint8_t volume_ = 0;
    int bpm_ = 120, beat_ = -1;
    uint32_t started_ = 0;
    bool failed_ = false;
};

} // namespace wolfy
