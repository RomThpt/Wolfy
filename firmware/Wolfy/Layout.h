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
inline constexpr Rect page{101, 0, 76, 27};
inline constexpr Rect back{0, 0, 48, 32};
inline constexpr Rect title{52, 0, 128, 32};
inline constexpr Rect battery{184, 0, 56, 32};

inline constexpr Rect companion[]{
    {101, 33, 135, 30}, {101, 67, 135, 30}, {101, 101, 135, 30}
};
inline constexpr Rect tools[]{
    companion[0], companion[1], companion[2], {4, 33, 92, 98}
};
inline constexpr Rect remote[]{
    {4, 35, 113, 46}, {123, 35, 113, 46},
    {4, 85, 113, 46}, {123, 85, 113, 46}
};
inline constexpr Rect controls[]{
    remote[0], remote[1], remote[2], remote[3], {110, 0, 70, 32}
};
inline constexpr Rect settings[]{
    {4, 33, 113, 30}, {123, 33, 113, 30},
    {4, 67, 113, 30}, {123, 67, 113, 30},
    {4, 101, 113, 30}, {123, 101, 113, 30}
};
inline constexpr Rect sleep[]{
    {4, 85, 113, 46}, {123, 85, 113, 46}
};
inline constexpr Rect level[]{
    {170, 35, 66, 46}, {170, 85, 66, 46}
};
inline constexpr Rect nearby[]{
    {170, 35, 66, 30}, {170, 101, 66, 30}, {170, 68, 66, 30}
};
// Keep the two receiver actions first in KEY1 order.
inline constexpr Rect radios[]{
    {170, 35, 66, 30}, {170, 101, 66, 30}, {170, 68, 66, 30}, {4, 35, 162, 96}
};
inline constexpr Rect themes[]{
    {170, 35, 66, 30}, {170, 68, 66, 30}, {170, 101, 66, 30}
};
} // namespace layout
} // namespace wolfy
