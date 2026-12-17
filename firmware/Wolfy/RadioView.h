#pragma once

#include <cstdio>
#include "Radios.h"
#include "ToolboxView.h"

namespace wolfy::ui {

template<class Canvas>
void pulseStats(Canvas& c, int y, const PulseStats& stats) {
    const char* names[]{"Min", "Mean", "Max >"};
    const int levels[]{stats.minimum, stats.mean(), stats.maximum};
    for (int i = 0; i < 3; ++i) {
        char value[12];
        std::snprintf(value, sizeof value, "%d", levels[i]);
        label(c, {10 + 50 * i, y, 50, 10}, names[i], 1, muted);
        label(c, {10 + 50 * i, y + 10, 50, 13}, stats.count ? value : "--", 1.25f);
    }
}

template<class Canvas>
void radioPulse(Canvas& c, const Radios& app) {
    const auto& pulse = app.pulse();
    char value[12];
    std::snprintf(value, sizeof value, "%d dBm", pulse.sample(0).dbm);
    if (app.high()) {
        label(c, {10, 38, 68, 16}, "Listening", 1.25f, mint);
        label(c, {78, 38, 37, 16}, "HIGH", 1.25f, amber);
    } else label(c, {10, 38, 105, 16}, "Listening", 1.5f, mint);
    label(c, {10, 54, 105, 23}, value, 2, app.high() ? amber : white);
    theme::drawListener(c, 119, 38, pulse.alert());

    c.fillRect(10, 80, 150, 24, background);
    for (int i = 0; i < pulse.count(); ++i) {
        const auto sample = pulse.sample(i);
        const int height = 1 + 23 * sample.strength() / 80;
        c.fillRect(157 - 3 * i, 104 - height, 2, height, sample.peak ? amber : mint);
    }

    if (!app.showPeaks()) {
        pulseStats(c, 105, pulse.stats());
        return;
    }
    label(c, {10, 112, 42, 16}, "Peaks >", 1, muted);
    for (int i = 0; i < Pulse::peakCapacity; ++i) {
        const bool present = i < pulse.peakCount();
        if (present) std::snprintf(value, sizeof value, "%d", pulse.peak(i));
        label(c, {52 + 36 * i, 112, 36, 16}, present ? value : "--", 1.25f);
    }
}

template<class Canvas>
void channelEnergy(Canvas& c, const Radios& app) {
    char value[24];
    std::snprintf(value, sizeof value, "Ch %d", app.channel());
    label(c, {10, 38, 54, 16}, value, 1.5f, mint);
    std::snprintf(value, sizeof value, "%d dBm", app.dbm());
    label(c, {64, 38, 96, 16}, app.fresh() ? value : "-- dBm", 1.5f);

    // Left to right, 11 through 26. Empty slots have no measurements.
    c.fillRect(10, 55, 150, 18, background);
    for (int ch = Radios::firstChannel; ch <= Radios::lastChannel; ++ch) {
        const auto& stats = app.channelStats(ch);
        const int x = 14 + (ch - Radios::firstChannel) * 9;
        if (stats.count) {
            const int dbm = stats.mean();
            const int strength = dbm < -120 ? 0 : dbm > -40 ? 80 : dbm + 120;
            const int height = 1 + 13 * strength / 80;
            c.fillRect(x, 69 - height, 7, height, ch == app.channel() ? amber : mint);
        }
        c.fillRect(x, 71, 7, 2, ch == app.channel() ? white : muted);
    }
    pulseStats(c, 74, app.channelStats(app.channel()));
}

template<class Canvas>
void radios(Canvas& c, int focus, const Radios& app) {
    const bool lora = app.mode() == RadioMode::LoRa;
    const bool ieee = app.mode() == RadioMode::Ieee;
    for (int i = 0; i < 4; ++i) tile(c, layout::radios[i], focus == i);
    label(c, layout::radios[0], lora ? "Stop" : "LoRa", 2);
    label(c, layout::radios[1], ieee ? "Stop" : "802.15.4", ieee ? 2 : 1.25f);
    char value[48];
    std::snprintf(value, sizeof value, "%d", ieee ? app.channel() : app.threshold());
    label(c, {170, 70, 66, 12}, ieee ? "Channel >" : "Limit >", 1, muted);
    label(c, {170, 82, 66, 15}, value, 1.5f, app.high() ? amber : white);

    if (app.stopping()) {
        label(c, {4, 48, 162, 25}, app.message(), 2, amber);
        label(c, {4, 84, 162, 24}, "Retrying...", 1.5f);
        return;
    }
    if (lora) {
        radioPulse(c, app);
        return;
    }
    if (const auto* stats = app.summary()) {
        if (ieee) {
            char power[12];
            std::snprintf(power, sizeof power, "%d", app.dbm());
            std::snprintf(value, sizeof value, "802.15.4 Ch %d  %s dBm", app.channel(),
                          app.fresh() ? power : "--");
            label(c, {4, 38, 162, 18}, value, 1, mint);
        } else label(c, {4, 38, 162, 18}, "LoRa history (dBm)", 1.25f, mint);
        std::snprintf(value, sizeof value, "LoRa %d/%d  %d samples >", app.historyPage(),
                      app.historyCount(), stats->count);
        label(c, {4, 56, 162, 15}, value, 1);
        pulseStats(c, 74, *stats);
    } else if (ieee) {
        channelEnergy(c, app);
    } else {
        const bool error = *app.message();
        label(c, {4, 41, 162, 23}, error ? app.message() : "Radios off", 2, error ? amber : white);
        label(c, {4, 64, 162, 18}, "Listen up to 1 min", 1.25f);
        label(c, {4, 84, 162, 15}, app.historyCount() ? "LoRa history >" : "No history", 1, muted);
    }
    // Visible before either a cold start or a switch from 802.15.4.
    label(c, {4, 101, 162, 24}, "LoRa needs antenna", 1.25f, amber);
}

} // namespace wolfy::ui
