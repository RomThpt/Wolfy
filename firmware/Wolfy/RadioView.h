#pragma once

#include <cstdio>
#include "Radios.h"
#include "ToolboxView.h"

namespace wolfy::ui {

template<class Canvas>
void radios(Canvas& c, int focus, const Radios& app) {
    const bool lora = app.mode() == RadioMode::LoRa;
    const bool ieee = app.mode() == RadioMode::Ieee;
    tile(c, layout::level[0], focus == 0);
    tile(c, layout::level[1], focus == 1);
    label(c, layout::level[0], lora ? "Stop" : "LoRa", 2);
    label(c, layout::level[1], ieee ? "Stop" : "802.15.4", ieee ? 2 : 1.25f);

    tile(c, {4, 35, 162, 96}, false);
    if (app.stopping()) {
        label(c, {4, 48, 162, 25}, app.message(), 2, amber);
        label(c, {4, 84, 162, 24}, "Retrying...", 1.5f);
        return;
    }
    if (lora || ieee) {
        char value[12];
        std::snprintf(value, sizeof(value), "%d dBm", app.dbm());
        label(c, {4, 39, 162, 21}, lora ? "LoRa 868 MHz" : "802.15.4 Ch 15", 1.5f, mint);
        label(c, {4, 63, 162, 32}, value, 3);
    } else {
        const bool error = *app.message();
        label(c, {4, 41, 162, 23}, error ? app.message() : "Radios off", 2, error ? amber : white);
        label(c, {4, 69, 162, 20}, "Listen up to 1 min", 1.5f);
    }
    // Visible before either a cold start or a switch from 802.15.4.
    label(c, {4, 101, 162, 24}, "Attach LoRa antenna", 1.25f, amber);
}

} // namespace wolfy::ui
