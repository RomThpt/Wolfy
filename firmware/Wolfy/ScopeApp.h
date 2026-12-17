#pragma once

#include <cstdio>
#include <optional>
#include "AppSDK.h"
#include "ToolboxView.h"

namespace wolfy {

class ScopeApp {
public:
    static constexpr AppDescriptor descriptor{"Scope", layout::themes};
    static constexpr int capacity = 64;

    bool active() const { return running_; }
    int size() const { return count_; }

    // Oldest first. A failed conversion occupies a gap on the time axis.
    std::optional<int> sample(int index) const {
        if (index < 0 || index >= count_) return {};
        const auto& pair = history_[(next_ + capacity - count_ + index) % capacity];
        const auto raw = d3_ ? pair.d3 : pair.d2;
        if (!raw || *raw < 0 || *raw > 4095) return {};
        return raw;
    }

    template<class Devices>
    bool update(uint32_t now, int pressed, Devices& devices, const char*) {
        if (pressed == 1) d3_ = !d3_;
        if (pressed == 2) automatic_ = !automatic_;
        if (pressed == 0) {
            running_ = !running_;
            if (running_) count_ = next_ = 0;
        }
        if (!running_ || (pressed != 0 && now - last_ < 50)) return pressed >= 0;
        last_ = now;
        const auto pair = devices.ports.hat();
        history_[next_] = {pair.d2, pair.d3};
        next_ = (next_ + 1) % capacity;
        if (count_ < capacity) ++count_;
        return true;
    }

    template<class Devices>
    void leave(Devices&) { *this = {}; }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        const char* labels[]{running_ ? "Stop" : "Start", d3_ ? "D3" : "D2",
                             automatic_ ? "Auto" : "Full"};
        for (int i = 0; i < 3; ++i) {
            ui::tile(c, layout::themes[i], i == focus);
            ui::label(c, layout::themes[i], labels[i], 1.5f);
        }
        const auto current = sample(count_ - 1);
        char value[16] = "-";
        if (current) std::snprintf(value, sizeof value, "%d", *current);
        const char* state = !count_ ? "HAT ADC" : !running_ ? "Held" : current ? "Live" : "ADC error";
        ui::label(c, {4, 33, 95, 22}, state, 1.5f, ui::muted);
        ui::label(c, {99, 33, 67, 22}, value, 2);
        int low = 0, high = 4095;
        if (automatic_) {
            int minValue = 4095, maxValue = 0;
            for (int i = 0; i < count_; ++i) {
                if (auto v = sample(i)) {
                    if (*v < minValue) minValue = *v;
                    if (*v > maxValue) maxValue = *v;
                }
            }
            if (minValue <= maxValue) {
                low = minValue / 64 * 64;
                high = maxValue / 64 * 64 + 63;
            }
        }
        char top[12], bottom[12];
        std::snprintf(top, sizeof top, "%d", high);
        std::snprintf(bottom, sizeof bottom, "%d", low);
        ui::label(c, {3, 55, 30, 12}, top, 1);
        ui::label(c, {3, 104, 30, 12}, bottom, 1);
        c.fillRect(35, 55, 130, 61, ui::panel);
        c.fillRect(35, 85, 130, 1, ui::line);
        int previous = -1;
        for (int i = 0; i < count_; ++i) {
            const auto v = sample(i);
            if (!v) {
                previous = -1;
                continue;
            }
            const int x = 36 + 2 * (capacity - count_ + i);
            const int y = 114 - (*v - low) * 58 / (high - low);
            if (previous != -1) {
                const int start = y < previous ? y : previous;
                c.fillRect(x, start, 1, std::abs(y - previous) + 1, ui::mint);
            }
            c.fillRect(x, y, 2, 1, ui::mint);
            previous = y;
        }
        ui::label(c, {4, 117, 162, 16}, "Raw counts / ~50 ms each", 1, ui::muted);
    }

private:
    struct Pair { std::optional<int> d2, d3; };
    Pair history_[capacity]{};
    int next_ = 0, count_ = 0;
    uint32_t last_ = 0;
    bool running_ = false, d3_ = false, automatic_ = false;
};

} // namespace wolfy
