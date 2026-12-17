#pragma once

#include "ToolboxView.h"
#include "ThemeInstall.h"

namespace wolfy::ui {

template<class Canvas>
void themes(Canvas& c, int focus, const ThemeInstall& app) {
    const bool wifi = app.mode() == ThemeMode::Wifi;
    const bool usb = app.mode() == ThemeMode::Usb;
    const char* buttons[]{usb ? "Stop" : "USB", wifi ? "Stop" : "Wi-Fi", "Reset"};
    for (int i = 0; i < 3; ++i) {
        tile(c, layout::themes[i], i == focus);
        label(c, layout::themes[i], buttons[i], 1.5f);
    }
    c.fillRoundRect(4, 35, 162, 96, 8, panel);
    if (app.stopping()) {
        label(c, {4, 45, 162, 32}, app.message(), 2, amber);
        label(c, {4, 80, 162, 32}, "Retrying...", 1.5f);
    } else if (wifi) {
        label(c, {4, 40, 162, 20}, "Wi-Fi: Wolfy", 2, amber);
        label(c, {4, 65, 162, 10}, "Password", 1, muted);
        label(c, {4, 78, 162, 20}, app.password(), 2);
        label(c, {4, 104, 162, 20}, "http://192.168.4.1", 1.5f);
    } else if (usb) {
        label(c, {4, 42, 162, 24}, "USB ready", 2, amber);
        label(c, {4, 74, 162, 20}, "Use theme packer", 1.5f);
        label(c, {4, 102, 162, 18}, "Waiting up to 2 min", 1, muted);
    } else {
        label(c, {4, 43, 162, 18}, "ACTIVE THEME", 1, muted);
        const auto name = theme::name();
        label(c, {4, 65, 162, 24}, name, std::strlen(name) <= 12 ? 2 : 1);
        label(c, {4, 98, 162, 20}, *app.message() ? app.message() : "Choose USB or Wi-Fi",
              *app.message() ? 1.5f : 1, amber);
    }
}

} // namespace wolfy::ui
