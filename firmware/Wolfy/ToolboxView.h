#pragma once

#include <cstdlib>
#include <cstring>
#include "Layout.h"
#include "Theme.h"

namespace wolfy::ui {

// Keep concrete RGB565 types for M5GFX's templated color overloads.
// Resolve all eight roles together at the start of each frame.
struct Palette {
    uint16_t background = theme::color(1);
    uint16_t panel = theme::color(2);
    uint16_t selected = theme::color(3);
    uint16_t accent = theme::color(4);
    uint16_t text = theme::color(5);
    uint16_t muted = theme::color(6);
    uint16_t line = theme::color(7);
    uint16_t success = theme::color(8);

    Palette() {
        // V1 only guarantees contrast for accent, text and muted.
        const int brightness = theme::detail::luma(success);
        if (std::abs(brightness - theme::detail::luma(background)) < 55 ||
            std::abs(brightness - theme::detail::luma(panel)) < 55) success = accent;
    }
};

inline Palette palette;
inline const auto& background = palette.background;
inline const auto& panel = palette.panel;
inline const auto& selected = palette.selected;
inline const auto& amber = palette.accent;
inline const auto& white = palette.text;
inline const auto& muted = palette.muted;
inline const auto& line = palette.line;
inline const auto& mint = palette.success;

template<typename Canvas>
void label(Canvas& c, Rect r, const char* text, float size, uint16_t ink = white) {
    c.setTextColor(ink);
    c.setTextSize(size);
    const int width = int(std::strlen(text)) * int(6 * size);
    c.drawString(text, r.x + (r.w - width) / 2, r.y + (r.h - int(8 * size)) / 2);
}

template<typename Canvas>
void tile(Canvas& c, Rect r, bool focus) {
    if (focus) {
        c.fillRoundRect(r.x, r.y, r.w, r.h, 8, amber);
        c.fillRoundRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, 6, selected);
    } else {
        c.fillRoundRect(r.x, r.y, r.w, r.h, 8, panel);
    }
}

} // namespace wolfy::ui
