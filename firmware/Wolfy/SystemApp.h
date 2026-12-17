#pragma once

#include <cmath>
#include <cstdio>
#include <cstring>
#include "AppSDK.h"
#include "ToolboxView.h"

namespace wolfy {

struct SystemReading {
    uint32_t freeHeap = 0;
    uint32_t flashBytes = 0;
    float chipC = NAN;
    uint64_t uptimeSeconds = 0;
    int utcMinutes = -1;
};

class SystemApp {
public:
    static constexpr AppDescriptor descriptor{"System"};

    template<class Devices>
    bool update(uint32_t now, int, Devices& devices, const char* radioStatus) {
        const bool changed = std::strcmp(radio_, radioStatus) != 0;
        radio_ = radioStatus;
        if (sampled_ && now - last_ < 1000) return changed;
        reading_ = devices.system.read();
        sampled_ = true;
        last_ = now;
        return true;
    }

    template<class Devices>
    void leave(Devices&) { sampled_ = false; }

    template<class Canvas>
    void render(Canvas& canvas, int) const {
        const auto& r = reading_;
        char heap[20], flash[20] = "-", temp[16] = "-", up[24], clock[12] = "Unset";
        std::snprintf(heap, sizeof heap, "%lu KiB", (unsigned long)(r.freeHeap / 1024));
        if (r.flashBytes)
            std::snprintf(flash, sizeof flash, "%lu KiB", (unsigned long)(r.flashBytes / 1024));
        if (std::isfinite(r.chipC) && r.chipC >= -100 && r.chipC <= 200)
            std::snprintf(temp, sizeof temp, "%.1f C", double(r.chipC));
        const auto s = r.uptimeSeconds;
        std::snprintf(up, sizeof up, "%llud %02u:%02u:%02u", (unsigned long long)(s / 86400),
                      unsigned(s / 3600 % 24), unsigned(s / 60 % 60), unsigned(s % 60));
        if (r.utcMinutes >= 0 && r.utcMinutes < 1440)
            std::snprintf(clock, sizeof clock, "%02d:%02d", r.utcMinutes / 60, r.utcMinutes % 60);
        const char* names[]{"Free RAM", "Flash", "Chip temp", "Uptime", "Time UTC", "Radio"};
        const char* values[]{heap, flash, temp, up, clock, radio_};
        for (int i = 0; i < 6; ++i) {
            const Rect r{4 + (i % 2) * 119, 33 + (i / 2) * 34, 113, 30};
            canvas.fillRoundRect(r.x, r.y, r.w, r.h, 5, ui::panel);
            ui::label(canvas, {r.x, r.y, r.w, 13}, names[i], 1, ui::muted);
            ui::label(canvas, {r.x, r.y + 12, r.w, 18}, values[i],
                      std::strlen(values[i]) > 11 ? 1 : 1.5f, ui::white);
        }
    }

private:
    SystemReading reading_;
    const char* radio_ = "Off";
    uint32_t last_ = 0;
    bool sampled_ = false;
};

} // namespace wolfy
