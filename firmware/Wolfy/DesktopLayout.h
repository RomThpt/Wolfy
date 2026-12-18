#pragma once

#include <iterator>
#include "Layout.h"

namespace wolfy::layout {

inline constexpr Rect desktop[]{
    {4, 101, 92, 32}, {100, 101, 136, 32}, {104, 16, 80, 80}, battery
};

inline constexpr Rect menuRows[]{
    {4, 33, 224, 32}, {4, 67, 224, 32}, {4, 101, 224, 32}
};
inline constexpr int visibleRows = std::size(menuRows);

// Keep the selection centered where possible. Touch and drawing share
// this window, including at the first and last item of short lists.
constexpr int menuFirst(int focus, int count) {
    if (count <= visibleRows || focus <= visibleRows / 2) return 0;
    const int first = focus - visibleRows / 2;
    return first < count - visibleRows ? first : count - visibleRows;
}

constexpr int menuHit(int x, int y, int focus, int count) {
    const int first = menuFirst(focus, count);
    for (int i = 0; i < visibleRows && first + i < count; ++i) {
        if (menuRows[i].contains(x, y)) return first + i;
    }
    return -1;
}

} // namespace wolfy::layout

namespace wolfy::ui {
inline constexpr const char* categories[]{
    "Messages", "Radio", "Control", "Tools", "Play", "Settings"
};
} // namespace wolfy::ui
