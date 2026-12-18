#pragma once

#include <cstdio>
#include "DesktopLayout.h"
#include "ToolboxView.h"

namespace wolfy::ui {

template<typename Canvas>
void batteryHeader(Canvas& c, const char* percent, bool stopping) {
    constexpr auto b = layout::battery;
    if (stopping) {
        label(c, b, "Stopping", 1, amber);
        return;
    }
    label(c, {b.x, b.y, 26, b.h}, percent, 1);
    const int x = b.x + 29;
    c.fillRoundRect(x, 10, 20, 12, 2, white);
    c.fillRect(x + 1, 11, 18, 10, background);
    c.fillRect(x + 20, 14, 2, 4, white);
    if (percent[0] == '-') {
        label(c, {x, 10, 20, 12}, "?", 1);
    } else {
        const int width = (16 * std::atoi(percent) + 99) / 100;
        if (width) c.fillRect(x + 2, 12, width, 8, mint);
    }
}

namespace desktopArt {

// Nine columns on a two-pixel grid. The last two glyphs are the desktop shortcuts.
enum Icon { Messages, Radio, Control, Tools, Play, Settings, Menu, Favorites };
inline constexpr uint16_t glyphs[][9]{
    {0x0fe, 0x101, 0x101, 0x155, 0x101, 0x101, 0x13e, 0x140, 0x180},
    {0x082, 0x101, 0x129, 0x155, 0x139, 0x111, 0x092, 0x010, 0x038},
    {0x000, 0x040, 0x1ff, 0x040, 0x000, 0x004, 0x1ff, 0x004, 0x000},
    {0x00c, 0x019, 0x019, 0x01f, 0x03e, 0x070, 0x0e0, 0x1c0, 0x080},
    {0x000, 0x0fe, 0x101, 0x145, 0x1e9, 0x141, 0x1bb, 0x0c6, 0x000},
    {0x038, 0x0ba, 0x1ff, 0x0c6, 0x0c6, 0x0c6, 0x1ff, 0x0ba, 0x038},
    {0x000, 0x17f, 0x000, 0x000, 0x17f, 0x000, 0x000, 0x17f, 0x000},
    {0x010, 0x038, 0x038, 0x1ff, 0x0fe, 0x07c, 0x07c, 0x06c, 0x082}
};
static_assert(std::size(categories) == Menu);

template<typename Canvas>
void icon(Canvas& c, int x, int y, int index, uint16_t ink) {
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (glyphs[index][row] & (0x100 >> col))
                c.fillRect(x + 2 * col, y + 2 * row, 2, 2, ink);
        }
    }
}

template<typename Canvas>
void pine(Canvas& c, int x, int feet, int step, uint16_t ink) {
    constexpr int branches[]{1, 1, 3, 5, 3, 5, 7, 5, 7, 9, 1, 1};
    for (int i = 0; i < 12; ++i) {
        c.fillRect(x - branches[i] / 2 * step, feet - (12 - i) * step,
                   branches[i] * step, step, ink);
    }
}

template<typename Canvas>
void landscape(Canvas& c, int frame) {
    // At dusk the last light lies on the lake, between two wooded banks.
    // Use the companion's four frames so animation needs no extra wakeups.
    constexpr int glint[]{0, 2, 4, 2};
    const int drift = glint[frame];
    for (int x : {26, 72, 131, 197, 217}) {
        const int y = 30 + x % 17;
        c.fillRect(x, y, 2, 2, muted);
        if (x % 4 == frame) {
            c.fillRect(x - 2, y, 6, 2, muted);
            c.fillRect(x, y - 2, 2, 6, muted);
        }
    }
    const auto sun = theme::color(14);
    c.fillRect(72, 46, 16, 24, sun);
    c.fillRect(70, 48, 20, 20, sun);
    c.fillRect(68, 50, 24, 16, sun);
    c.fillRect(66, 54, 28, 8, sun);
    c.fillRect(56 + drift, 56, 22, 2, background);
    c.fillRect(82 + drift, 60, 26, 2, background);

    constexpr int ridge[]{
        56, 54, 50, 46, 44, 48, 50, 54, 58, 60, 58, 54, 56, 60, 62,
        64, 64, 66, 66, 68, 68, 66, 64, 60, 58, 60, 60, 62, 58, 54,
        52, 48, 52, 54, 58, 56, 60, 64, 62, 58, 54, 52, 48, 50, 52,
        56, 54, 50, 48, 44, 40, 44, 48, 50, 52, 50, 46, 44, 42, 38
    };
    static_assert(std::size(ridge) * 4 == 240);
    for (int i = 0; i < int(std::size(ridge)); ++i) {
        c.fillRect(i * 4, ridge[i], 4, 72 - ridge[i], selected);
        if (ridge[i] < 50 && i < 20) c.fillRect(i * 4, ridge[i], 4, 2, line);
    }
    c.fillRect(0, 72, 240, 24, panel);
    c.fillRect(22, 72, 92, 2, line);
    c.fillRect(67 + drift, 72, 26, 2, sun);
    c.fillRect(72 - drift, 76, 16, 2, sun);
    c.fillRect(74 + drift, 80, 12, 2, sun);
    c.fillRect(76 - drift, 84, 6, 2, sun);
    c.fillRect(26, 76, 34, 2, selected);
    c.fillRect(44 + drift, 82, 16, 2, line);
    c.fillRect(86 + drift, 78, 20, 2, selected);
    for (int x : {10, 22, 36, 44, 52, 108, 186, 194, 212, 224, 232})
        pine(c, x, 74, x % 3 == 0 ? 2 : 1, theme::color(10));
    for (int x : {16, 30, 200, 220, 230})
        pine(c, x, 88, x == 16 || x == 220 ? 4 : 2, background);
    c.fillRect(0, 82, 34, 14, background);
    c.fillRect(0, 86, 48, 10, background);
    c.fillRect(0, 90, 62, 6, background);
    c.fillRect(104, 84, 136, 12, background);
    c.fillRect(94, 88, 18, 8, background);
    c.fillRect(84, 92, 14, 4, background);
    c.fillRect(104, 84, 76, 2, line);
    c.fillRect(94, 88, 14, 2, line);
}

} // namespace desktopArt

template<typename Canvas>
void desktop(Canvas& c, const Companion& companion, int utc, const char* percent,
             bool stopping, int focus = 0) {
    c.fillScreen(background);
    desktopArt::landscape(c, companion.frame());
    constexpr auto wolf = layout::desktop[2];
    theme::drawSprite(c, wolf.x, wolf.y, companion.pose(), companion.frame());
    if (focus == 2) {
        // Leave the upper corners open beside the clock and the 100% label.
        for (int x : {wolf.x - 3, wolf.x + wolf.w + 1}) {
            c.fillRect(x, wolf.y + 8, 2, wolf.h - 8, amber);
            c.fillRect(x < wolf.x ? x : x - 6, wolf.y + wolf.h, 8, 2, amber);
        }
    }
    char clock[12] = "--:--";
    if (utc >= 0 && utc < 1440)
        std::snprintf(clock, sizeof clock, "%02d:%02d", utc / 60, utc % 60);
    label(c, {6, 0, 68, 32}, clock, 2);
    label(c, {74, 3, 24, 32}, "UTC", 1, muted);

    if (focus == 3) tile(c, layout::battery, true);
    batteryHeader(c, percent, stopping);
    if (!stopping && companion.pose() == Pose::Charging) {
        c.fillRect(172, 2, 2, 2, mint);
        c.fillRect(170, 4, 3, 2, mint);
        c.fillRect(168, 6, 4, 2, mint);
        c.fillRect(166, 8, 9, 2, mint);
        c.fillRect(170, 10, 4, 2, mint);
        c.fillRect(169, 12, 3, 2, mint);
        c.fillRect(168, 14, 2, 2, mint);
    }
    for (int i = 0; i < 2; ++i) {
        const auto r = layout::desktop[i];
        const auto ink = i == focus ? background : white;
        c.fillRoundRect(r.x, r.y, r.w, r.h, 7, i == focus ? amber : panel);
        desktopArt::icon(c, r.x + 10, r.y + 7, desktopArt::Menu + i, ink);
        label(c, {r.x + 30, r.y, r.w - 34, r.h}, i ? "Favorites" : "Menu",
              i ? 1.5f : 2, ink);
    }
}

struct NoMenuTool {
    int operator()(int) const { return -1; }
};

template<typename Canvas, typename Name, typename Tool = NoMenuTool>
void menu(Canvas& c, const char* title, int focus, int count, Name name,
          const char* percent, bool stopping, bool categoryList = false, Tool tool = {}) {
    c.fillScreen(background);
    label(c, layout::back, "< Back", 1);
    const int titleSize = std::strlen(title);
    label(c, layout::title, title, titleSize <= 10 ? 2 : titleSize <= 14 ? 1.5f : 1);
    batteryHeader(c, percent, stopping);
    const int first = layout::menuFirst(focus, count);
    for (int i = 0; i < layout::visibleRows && first + i < count; ++i) {
        const auto r = layout::menuRows[i];
        const int index = first + i;
        const bool active = index == focus;
        const auto ink = active ? background : white;
        c.fillRoundRect(r.x, r.y, r.w, r.h, 7, active ? amber : panel);
        const int id = tool(index);
        if (categoryList && index < int(std::size(categories))) {
            desktopArt::icon(c, r.x + 10, r.y + 7, index, active ? ink : amber);
        } else if (id >= 0 && id < 8) {
            // V1 art can use the accent color. Keep it off the focus fill.
            if (active) c.fillRoundRect(r.x + 7, r.y + 4, 24, 24, 4, panel);
            theme::drawIcon(c, r.x + 11, r.y + 8, id);
        } else if (id >= 8) {
            for (int x : {12, 20})
                for (int y : {9, 17}) c.fillRect(r.x + x, r.y + y, 6, 6, active ? ink : amber);
        }
        const char* text = name(index);
        const int length = std::strlen(text);
        const int left = categoryList || id >= 0 ? 38 : 10;
        const int width = r.w - left - 24;
        const float scale = length * 12 <= width ? 2 : length * 9 <= width ? 1.5f : 1;
        label(c, {r.x + left, r.y, length * int(6 * scale), r.h}, text, scale, ink);
        if (active) label(c, {r.x + r.w - 24, r.y, 22, r.h}, ">", 2, ink);
    }
    if (count > layout::visibleRows) {
        constexpr int track = 96;
        const int height = track * layout::visibleRows / count;
        const int y = first * (track - height) / (count - layout::visibleRows);
        c.fillRect(233, 35, 3, track, selected);
        c.fillRect(233, 35 + y, 3, height, amber);
    }
}

} // namespace wolfy::ui
