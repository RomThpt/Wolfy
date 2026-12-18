#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Battery.h"
#include "Level.h"
#include "LifeView.h"
#include "SettingsView.h"
#include "Navigation.h"
#include "NearbyView.h"
#include "PortsView.h"
#include "RadioView.h"
#include "ThemeView.h"
#include "Toolbox.h"

namespace wolfy {
namespace ui {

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
void header(Canvas& c, const Navigation& nav, const char* percent, bool stopping) {
    if (nav.screen() == Screen::Launcher) {
        // A two-pixel grid with a stepped slant for the WOLFY wordmark.
        static constexpr char logo[][36] = {
            "##...##.######.##.....######.##..##",
            "##...##.######.##.....######.##..##",
            "##...##.##..##.##.....##.....##..##",
            "##.#.##.##..##.##.....#####...####.",
            "##.#.##.##..##.##.....#####....##..",
            "#######.##..##.##.....##.......##..",
            ".##.##..######.######.##.......##..",
            ".##.##..######.######.##.......##.."
        };
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 35; ++x) {
                if (logo[y][x] == '#') c.fillRect(10 - y / 2 + x * 2, 6 + y * 2, 2, 2, amber);
            }
        }
        constexpr auto p = layout::page;
        c.fillRoundRect(p.x, 2, p.w, p.h - 4, 6, selected);
        char page[16];
        std::snprintf(page, sizeof page, "%d/%d >", nav.pageIndex() + 1, Navigation::pageCount);
        if (nav.launcherUtc >= 0 && nav.launcherUtc < 1440) {
            label(c, {p.x, p.y, 36, p.h}, page, 1, amber);
            char time[12];
            std::snprintf(time, sizeof time, "%02d:%02d", nav.launcherUtc / 60, nav.launcherUtc % 60);
            label(c, {p.x + 36, p.y, 40, p.h}, time, 1);
        } else label(c, p, page, 1.5f, amber);
        c.fillRect(4, 27, 232, 1, amber);
    } else {
        static constexpr char arrow[][6] = {"..#..", ".#...", "#####", ".#...", "..#.."};
        constexpr auto back = layout::back;
        pixels(c, back.x + 10, back.y + back.h / 2, arrow, white);
        label(c, {back.x + 18, back.y, 30, back.h}, "Back", 1);
    }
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

template<typename Canvas>
void wolf(Canvas& c, const Companion& companion, bool focused, const char* caption) {
    constexpr auto r = layout::tools[3];
    if (focused) tile(c, r, true);
    theme::drawSprite(c, r.x + 6, r.y, companion.pose(), companion.frame());
    theme::drawIcon(c, r.x + 10, r.y + 80, 3);
    label(c, {r.x + 26, r.y + 80, 60, 16}, caption, 1, focused ? white : muted);
}

template<typename Canvas>
void launcher(Canvas& c, const Navigation& nav, const Companion& companion) {
    const int focus = nav.focus();
    if (focus >= Navigation::pageSize) {
        const int start = focus - focus % Navigation::pageSize;
        for (int i = 0; i < Navigation::pageSize && start + i < Navigation::toolCount; ++i) {
            const auto r = layout::remote[i];
            const int index = nav.settings().tool(start + i);
            const auto name = Navigation::descriptor(index).title;
            const auto ink = start + i == focus ? amber : white;
            tile(c, r, start + i == focus);
            if (index < Navigation::firstNative) {
                theme::drawIcon(c, r.x + 10, r.y + 15, index);
                label(c, {r.x + 32, r.y, 72, r.h}, name, 2, ink);
            } else {
                const auto length = std::strlen(name);
                label(c, r, name, length <= 8 ? 2 : length <= 12 ? 1.5f : 1, ink);
            }
        }
        return;
    }
    wolf(c, companion, focus == 3, "Wolfy");
    for (int i = 0; i < 3; ++i) {
        const auto r = layout::tools[i];
        tile(c, r, i == focus);
        theme::drawIcon(c, r.x + 10, r.y + 7, i);
        const auto name = Navigation::descriptor(i).title;
        label(c, {r.x + 36, r.y, int(std::strlen(name)) * 12, r.h}, name, 2,
              i == focus ? amber : white);
    }
}

template<typename Canvas>
void companionView(Canvas& c, int focus, const Companion& companion, bool soundSaved,
                   bool gyroReady) {
    lifeTitle(c, companion);
    wolf(c, companion, false, !soundSaved ? "Unsaved" : gyroReady ? "Twist" : "No gyro");
    const char* names[] = {"Pet", "Howl", companion.sound() ? "Sound on" : "Sound off"};
    for (int i = 0; i < 3; ++i) {
        tile(c, layout::companion[i], i == focus);
        label(c, layout::companion[i], names[i], 2, i == focus ? amber : white);
    }
}

template<typename Canvas>
void remote(Canvas& c, int focus, const char* model, bool configured, const char* status,
            bool climate) {
    constexpr const char* tv[] = {"Power", "Mute", "Vol -", "Vol +"};
    constexpr const char* ac[] = {"Off", "Fan only", "Cool 22 C", "Cool 24 C"};
    const auto r = layout::title;
    tile(c, r, focus == 4);
    const char* selector = climate ? "AC > TV" : "TV > AC";
    label(c, {r.x, r.y, r.w, 16}, configured && *status ? status : selector, 1, amber);
    char title[22];
    if (!configured) model = "No remote configured";
    if (std::strlen(model) > 21) {
        std::snprintf(title, sizeof(title), "%.18s...", model);
        model = title;
    }
    label(c, {r.x, r.y + 16, r.w, 16}, model, 1);
    for (int i = 0; i < 4; ++i) {
        tile(c, layout::remote[i], i == focus);
        label(c, layout::remote[i], climate ? ac[i] : tv[i], 2, configured ? white : muted);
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
                  const Level& level, const char* model, bool configured, const char* status,
                  const Companion& companion = {}, bool soundSaved = true, bool gyroReady = true,
                  const Toolbox& toolbox = {}, bool climate = false) {
    theme::dim = nav.settings().dim;
    ui::palette = {};
    canvas.fillScreen(ui::background);
    ui::header(canvas, nav, battery.percent, toolbox.stopping());
    switch (nav.screen()) {
    case Screen::Launcher: ui::launcher(canvas, nav, companion); break;
    case Screen::Controls:
    case Screen::Setup:
    case Screen::Arrange:
    case Screen::Clock:
    case Screen::Sleep:
        ui::settingsView(canvas, nav, soundSaved);
        break;
    case Screen::Native:
        ui::label(canvas, layout::title, NativeApps::descriptors[nav.nativeIndex()].title,
                  std::strlen(NativeApps::descriptors[nav.nativeIndex()].title) > 10 ? 1.5f : 2);
        toolbox.native.render(nav.nativeIndex(), canvas, nav.focus());
        break;
    case Screen::Companion:
        ui::companionView(canvas, nav.focus(), companion, soundSaved, gyroReady);
        break;
    case Screen::Remote: ui::remote(canvas, nav.focus(), model, configured, status, climate); break;
    case Screen::Level: ui::level(canvas, nav.focus(), level); break;
    case Screen::Battery: ui::battery(canvas, battery); break;
    case Screen::Ports:
        ui::label(canvas, layout::title, "Ports", 2);
        ui::ports(canvas, nav.focus(), toolbox.ports);
        break;
    case Screen::Nearby:
        ui::label(canvas, layout::title, "Nearby", 2);
        ui::nearby(canvas, nav.focus(), toolbox.nearby);
        break;
    case Screen::Radios:
        if (toolbox.radios.pulse().count())
            ui::label(canvas, layout::title, "LoRa 868 MHz", 1.5f);
        else if (toolbox.radios.mode() == RadioMode::Ieee && !toolbox.radios.stopping())
            ui::label(canvas, layout::title, "2.4 GHz", 2);
        else ui::label(canvas, layout::title, "Radios", 2);
        ui::radios(canvas, nav.focus(), toolbox.radios);
        break;
    case Screen::Themes:
        ui::label(canvas, layout::title, "Themes", 2);
        ui::themes(canvas, nav.focus(), toolbox.themes);
        break;
    }
}

} // namespace wolfy
