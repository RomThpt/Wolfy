#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Battery.h"
#include "Level.h"
#include "Navigation.h"

namespace wolfy {
namespace ui {

// RGB565, drawn onto a landscape canvas with the default 6 x 8 font.
constexpr uint16_t background = 0x0883;
constexpr uint16_t panel = 0x1926;
constexpr uint16_t selected = 0x31a3;
constexpr uint16_t amber = 0xfdc6;
constexpr uint16_t white = 0xf7be;
constexpr uint16_t muted = 0xa595;
constexpr uint16_t line = 0x426b;
constexpr uint16_t mint = 0x5676;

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

template<typename Canvas, size_t Rows, size_t Columns>
void pixels(Canvas& c, int cx, int cy, const char (&art)[Rows][Columns], uint16_t ink) {
    for (int y = 0; y < int(Rows); ++y) {
        for (int x = 0; x < int(Columns) - 1; ++x) {
            if (art[y][x] == '#') {
                c.fillRect(cx - int(Columns) + 1 + x * 2, cy - int(Rows) + y * 2, 2, 2, ink);
            }
        }
    }
}

template<typename Canvas>
void header(Canvas& c, Screen screen, const char* percent) {
    if (screen == Screen::Launcher) {
        static constexpr char wolf[][15] = {
            "#............#",
            "##..........##",
            "#.###.##.###.#",
            "##############",
            ".############.",
            ".##..####..##.",
            "#####.##.#####",
            "..##########..",
            "....######....",
            ".....#..#.....",
            "......##......"
        };
        pixels(c, 21, 16, wolf, amber);
        label(c, {40, 0, 60, 32}, "Wolfy", 2);
    } else {
        static constexpr char arrow[][6] = {"..#..", ".#...", "#####", ".#...", "..#.."};
        constexpr auto back = layout::back;
        pixels(c, back.x + 10, back.y + back.h / 2, arrow, white);
        label(c, {back.x + 18, back.y, 30, back.h}, "Back", 1);
    }
    constexpr auto b = layout::battery;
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

template<typename Canvas>
void launcher(Canvas& c, int focus) {
    static constexpr char remote[][14] = {
        "...#######...",
        "..#.......#..",
        "....#####....",
        "......#......",
        ".............",
        "...#######...",
        "..##.....##..",
        "..#..###..#..",
        "..#..###..#..",
        "..#.......#..",
        "..#.##.##.#..",
        "..#.......#..",
        "..#.##.##.#..",
        "..#.......#..",
        "..##.....##..",
        "...#######..."
    };
    constexpr const char* names[] = {"Remote", "Level", "Battery"};
    for (int i = 0; i < 3; ++i) {
        const auto r = layout::tools[i];
        tile(c, r, i == focus);
        label(c, {r.x, r.y + 58, r.w, 24}, names[i], 1.5f);
        const int x = r.x + r.w / 2;
        const int y = r.y + 36;
        const auto ink = i == focus ? amber : white;
        const auto fill = i == focus ? selected : panel;
        if (i == 0) {
            pixels(c, x, y, remote, ink);
        } else if (i == 1) {
            c.fillCircle(x, y, 15, ink);
            c.fillCircle(x, y, 13, fill);
            c.fillRect(x - 19, y - 1, 38, 2, ink);
            c.fillRect(x - 1, y - 19, 2, 38, ink);
            c.fillCircle(x, y, 8, fill);
            c.fillCircle(x, y, 5, ink);
        } else {
            c.fillRoundRect(x - 19, y - 10, 35, 20, 4, ink);
            c.fillRoundRect(x - 17, y - 8, 31, 16, 2, fill);
            c.fillRect(x + 17, y - 4, 3, 8, ink);
            for (int j = 0; j < 3; ++j) c.fillRect(x - 14 + j * 7, y - 5, 5, 10, ink);
        }
    }
}

template<typename Canvas>
void remote(Canvas& c, int focus, const char* model, bool configured, const char* status) {
    constexpr const char* names[] = {"Power", "Mute", "Vol -", "Vol +"};
    if (!configured) {
        label(c, layout::title, "No remote configured", 1);
    } else {
        char title[22];
        if (std::strlen(model) > 21) {
            std::snprintf(title, sizeof(title), "%.18s...", model);
            model = title;
        }
        const auto r = layout::title;
        if (*status) {
            label(c, {r.x, r.y, r.w, 16}, model, 1);
            label(c, {r.x, r.y + 16, r.w, 16}, status, 1, amber);
        } else {
            label(c, r, model, std::strlen(model) <= 10 ? 2 : 1);
        }
    }
    for (int i = 0; i < 4; ++i) {
        tile(c, layout::remote[i], i == focus);
        label(c, layout::remote[i], names[i], 2, configured ? white : muted);
    }
}

template<typename Canvas>
void angle(Canvas& c, int top, const char* axis, float degrees) {
    char value[8];
    std::snprintf(value, sizeof(value), "%+.1f", double(degrees));
    label(c, {86, top, 78, 10}, axis, 1, muted);
    label(c, {86, top + 12, 74, 16}, value, 2);
    c.drawCircle(123 + int(std::strlen(value)) * 6 + 2, top + 14, 2, white);
}

template<typename Canvas>
void level(Canvas& c, int focus, const Level& reading) {
    label(c, layout::title, reading.relative() ? "Level / Relative" : "Level",
          reading.relative() ? 1 : 2);
    const bool stable = reading.status() == LevelStatus::Stable;
    tile(c, layout::level[0], focus == 0);
    label(c, layout::level[0], "Zero", 2, stable ? white : muted);
    tile(c, layout::level[1], focus == 1);
    label(c, layout::level[1], "Reset", 2);
    if (!stable) {
        const bool moving = reading.status() == LevelStatus::Moving;
        label(c, {4, 35, 162, 96}, moving ? "Hold still" : "Sensor unavailable",
              moving ? 2 : 1.5f);
        return;
    }

    const float x = reading.xDegrees();
    const float y = reading.yDegrees();
    angle(c, 43, "X", x);
    angle(c, 78, "Y", y);
    label(c, {86, 111, 78, 16}, reading.centered() ? "Centered" : "Tilted", 1,
          reading.centered() ? mint : amber);

    // Expand small tilts at 4 px/degree, clipping radially at the rim.
    const float radius = std::sqrt(x * x + y * y);
    const float scale = radius > 7 ? 28 / radius : 4;
    c.drawCircle(44, 83, 38, muted);
    c.fillRect(7, 83, 75, 1, line);
    c.fillRect(44, 46, 1, 75, line);
    c.drawCircle(44, 83, 12, reading.centered() ? mint : white);
    c.fillCircle(44 + std::lround(x * scale), 83 + std::lround(y * scale), 7,
                 reading.centered() ? mint : amber);
}

template<typename Canvas>
void battery(Canvas& c, const BatteryDisplay& values) {
    label(c, layout::title, "Battery", 2);
    c.fillRoundRect(4, 35, 232, 96, 8, panel);
    label(c, {4, 43, 116, 12}, "Charge", 1, muted);
    label(c, {120, 43, 116, 12}, "Voltage", 1, muted);
    label(c, {4, 57, 116, 32}, values.percent, 4);
    label(c, {120, 57, 116, 32}, values.voltage, 2);
    c.fillRect(16, 95, 208, 1, line);
    label(c, {4, 96, 232, 35}, values.status, 2);
}

} // namespace ui

template<typename Canvas>
void renderScreen(Canvas& canvas, const Navigation& nav, const BatteryDisplay& battery,
                  const Level& level, const char* model, bool configured, const char* status) {
    canvas.fillScreen(ui::background);
    ui::header(canvas, nav.screen(), battery.percent);
    switch (nav.screen()) {
    case Screen::Launcher: ui::launcher(canvas, nav.focus()); break;
    case Screen::Remote: ui::remote(canvas, nav.focus(), model, configured, status); break;
    case Screen::Level: ui::level(canvas, nav.focus(), level); break;
    case Screen::Battery: ui::battery(canvas, battery); break;
    }
}

} // namespace wolfy
