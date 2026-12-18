#pragma once

#include <cstdio>
#include <cstring>
#include "Navigation.h"
#include "ToolboxView.h"

namespace wolfy::ui {

template<class Canvas>
void settingsView(Canvas& c, const Navigation& nav, bool saved) {
    const auto& prefs = nav.settings();
    char text[32];
    auto button = [&](const Rect* rects, int i, const char* name, bool enabled = true) {
        const auto r = rects[i];
        tile(c, r, nav.focus() == i);
        label(c, r, name, int(std::strlen(name)) * 9 <= r.w - 6 ? 1.5f : 1,
              enabled ? white : muted);
    };
    if (nav.screen() == Screen::Controls) {
        label(c, {49, 0, 60, 32}, "Favorites", 1);
        for (int i = 0; i < 4; ++i)
            button(layout::controls, i, Navigation::favoriteName(prefs.favorites[i]));
        button(layout::controls, 4, "Setup");
    } else if (nav.screen() == Screen::Setup) {
        const char* volumes[]{"Muted", "Vol low", "Vol mid", "Vol high"};
        label(c, layout::title, *nav.message ? nav.message : saved ? "Setup" : "Unsaved", 1.5f);
        button(layout::settings, 0, volumes[prefs.sound ? prefs.volume : 0]);
        button(layout::settings, 1, prefs.dim ? "Dim colors" : "Full colors");
        button(layout::settings, 2, prefs.saver ? "Saver 15s" : "Normal 30s");
        button(layout::settings, 3, "Set UTC");
        button(layout::settings, 4, "Arrange");
        button(layout::settings, 5, "Deep sleep");
    } else if (nav.screen() == Screen::Arrange) {
        const int slot = nav.selectedSlot();
        const int favorite = nav.favoriteSlot();
        std::snprintf(text, sizeof text, "%d. %s%s", slot + 1,
                      Navigation::favoriteName(prefs.tool(slot)), saved ? "" : " !");
        label(c, layout::title, text, std::strlen(text) <= 14 ? 1.5f : 1);
        button(layout::settings, 0, "< Tool");
        button(layout::settings, 1, "Tool >");
        const bool fixed = !nav.canMove(-1) && !nav.canMove(1);
        button(layout::settings, 2, fixed ? "Fixed" : "Earlier", nav.canMove(-1));
        button(layout::settings, 3, fixed ? "Fixed" : "Later", nav.canMove(1));
        std::snprintf(text, sizeof text, "%d: %s", favorite + 1,
                      Navigation::favoriteName(prefs.favorites[favorite]));
        button(layout::settings, 4, text);
        button(layout::settings, 5, "Pin here");
    } else if (nav.screen() == Screen::Clock) {
        std::snprintf(text, sizeof text, "UTC %02d:%02d", nav.utc / 60, nav.utc % 60);
        label(c, layout::title, *nav.message ? nav.message : text, 1.5f);
        button(layout::remote, 0, "Hour +");
        button(layout::remote, 1, "Minute +");
        button(layout::remote, 2, "Cancel");
        button(layout::remote, 3, "Set");
    } else {
        label(c, layout::title, "Deep sleep", 1.5f);
        label(c, {4, 33, 232, 24}, "Auto restart in 60 s", 1.5f);
        label(c, {4, 57, 232, 24}, "Keys and touch will be off", 1, muted);
        button(layout::sleep, 0, "Cancel");
        button(layout::sleep, 1, "Sleep 60s");
    }
}

} // namespace wolfy::ui
