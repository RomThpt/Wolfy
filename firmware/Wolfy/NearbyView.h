#pragma once

#include "Nearby.h"
#include "ToolboxView.h"

namespace wolfy::ui {

template<class Canvas>
void nearby(Canvas& c, int focus, const Nearby& app) {
    const bool wifi = app.mode() == NearbyMode::Wifi;
    const bool ble = app.mode() == NearbyMode::Ble;
    for (int i = 0; i < 2; ++i) {
        const auto button = layout::level[i];
        tile(c, button, i == focus);
        const bool active = i == 0 ? wifi : ble;
        label(c, button, active ? "Stop" : i == 0 ? "Wi-Fi" : "BLE", 2);
    }
    c.fillRoundRect(4, 35, 162, 96, 8, panel);
    if (app.stopping()) {
        label(c, {4, 45, 162, 32}, app.message(), 2, amber);
        label(c, {4, 80, 162, 32}, "Retrying...", 1.5f);
    } else if (wifi) {
        label(c, {4, 40, 162, 20}, "Wi-Fi: Wolfy", 2, mint);
        label(c, {4, 65, 162, 10}, "Password", 1, muted);
        label(c, {4, 78, 162, 20}, app.password(), 2);
        label(c, {4, 104, 162, 20}, "http://192.168.4.1", 1.5f);
    } else if (ble) {
        label(c, {4, 48, 162, 24}, "BLE on", 2, mint);
        label(c, {4, 77, 162, 20}, "Wolfy", 2);
        label(c, {4, 102, 162, 20}, "Battery service", 1.5f);
    } else {
        const bool error = *app.message();
        label(c, {4, 42, 162, 24}, "Sharing off", 2);
        label(c, {4, 74, 162, 20}, error ? app.message() : "Share battery", 1.5f,
              error ? amber : white);
        label(c, {4, 104, 162, 18}, "Until blank or 2 min", 1, muted);
    }
}

} // namespace wolfy::ui
