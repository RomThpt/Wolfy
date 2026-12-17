#pragma once

namespace wolfy {

struct Rect {
    int x, y, w, h;

    constexpr bool contains(int px, int py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

// All positions are in landscape pixels, in keyboard traversal order.
namespace layout {
inline constexpr Rect header{0, 0, 240, 32};
inline constexpr Rect back{0, 0, 48, 32};
inline constexpr Rect title{52, 0, 128, 32};
inline constexpr Rect battery{184, 0, 56, 32};

inline constexpr Rect tools[]{
    {4, 35, 74, 96}, {83, 35, 74, 96}, {162, 35, 74, 96}
};
inline constexpr Rect remote[]{
    {4, 35, 113, 46}, {123, 35, 113, 46},
    {4, 85, 113, 46}, {123, 85, 113, 46}
};
inline constexpr Rect level[]{
    {170, 35, 66, 46}, {170, 85, 66, 46}
};
} // namespace layout
} // namespace wolfy
