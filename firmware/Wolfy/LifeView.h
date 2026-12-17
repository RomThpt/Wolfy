#pragma once

#include <cstdio>
#include "ToolboxView.h"

namespace wolfy::ui {

template<class Canvas>
void lifeTitle(Canvas& c, const Companion& companion) {
    constexpr auto r = layout::title;
    constexpr const char* moods[] = {"Calm", "Happy", "Playful", "Proud", "Shy"};
    const auto& life = companion.life();
    char text[22];
    label(c, {r.x, r.y, 36, 16}, "Wolfy", 1);
    std::snprintf(text, sizeof text, "Lv %d  %d XP", life.level(), int(life.xp()));
    label(c, {r.x + 36, r.y, r.w - 36, 16}, text, 1, amber);
    int earned = 0;
    for (auto bits = life.badges(); bits; bits >>= 1) earned += bits & 1;
    std::snprintf(text, sizeof text, "%s  %d/9 badges",
                  life.failed() ? "Unsaved" : moods[int(life.mood())], earned);
    label(c, {r.x, r.y + 16, r.w, 16}, text, 1, muted);
}

} // namespace wolfy::ui
