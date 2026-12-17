#pragma once

#include <initializer_list>
#include <stddef.h>
#include <stdint.h>
#include "Companion.h"
#include "Evergreen.h"

namespace wolfy::theme {

inline constexpr size_t size = 52324;

namespace detail {

constexpr int spritePixels = 80 * 80;
constexpr int iconPixels = 16 * 16;
constexpr int iconsStart = 16 * spritePixels;
constexpr int headerSize = 96;
constexpr int animations = 58;
static_assert(sizeof(evergreenHeader) == headerSize);
static_assert(sizeof(evergreenArt) * 8 == iconsStart + 8 * iconPixels);
static_assert(headerSize + (iconsStart + 8 * iconPixels) / 2 + 4 == size);
static_assert(int(Pose::Run) == 8);

inline const uint8_t* active = nullptr;

inline const uint8_t* header() {
    return active ? active : evergreenHeader;
}

inline uint16_t rgb(const uint8_t* bytes, int index) {
    const uint8_t* p = bytes + 28 + (index - 1) * 2;
    return p[0] | p[1] << 8;
}

inline int luma(uint16_t c) {
    const int r = (c >> 11) << 3;
    const int g = ((c >> 5) & 63) << 2;
    const int b = (c & 31) << 3;
    return (299 * r + 587 * g + 114 * b) / 1000;
}

inline uint32_t crc32(const uint8_t* bytes, size_t count) {
    uint32_t crc = 0xffffffff;
    while (count--) {
        crc ^= *bytes++;
        for (int i = 0; i < 8; ++i) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
        }
    }
    return ~crc;
}

inline bool hasInk(const uint8_t* art, int count) {
    for (int i = 0; i < count; ++i) {
        if (art[i]) return true;
    }
    return false;
}

inline int pixel(int offset) {
    if (!active) {
        // The built-in silhouette needs only one bit per pixel.
        return (evergreenArt[offset / 32] >> (offset % 32)) & 1 ? 4 : 0;
    }
    const uint8_t pair = active[headerSize + offset / 2];
    return offset % 2 ? pair & 15 : pair >> 4;
}

} // namespace detail

inline bool valid(const uint8_t* bytes, size_t length) {
    if (!bytes || length != size || bytes[0] != 'W' || bytes[1] != 'F' ||
        bytes[2] != 'Y' || bytes[3] != '1' || bytes[27] || bytes[94] || bytes[95]) {
        return false;
    }

    bool visible = false;
    bool padding = false;
    for (int i = 4; i < 28; ++i) {
        if (!bytes[i]) padding = true;
        else if (padding || bytes[i] < 32 || bytes[i] > 126) return false;
        else if (bytes[i] != ' ') visible = true;
    }
    if (!visible) return false;
    for (int i = detail::animations; i < 94; ++i) {
        if (bytes[i] >= 16) return false;
    }
    for (int bg = 1; bg <= 3; ++bg) {
        for (int fg = 4; fg <= 6; ++fg) {
            const int delta = detail::luma(detail::rgb(bytes, fg)) -
                              detail::luma(detail::rgb(bytes, bg));
            if (delta > -55 && delta < 55) return false;
        }
    }

    const uint8_t* art = bytes + detail::headerSize;
    for (int i = 0; i < 24; ++i) {
        const int count = (i < 16 ? detail::spritePixels : detail::iconPixels) / 2;
        if (!detail::hasInk(art, count)) return false;
        art += count;
    }
    const uint32_t crc = detail::crc32(bytes, size - 4);
    for (int i = 0; i < 4; ++i) {
        if (art[i] != uint8_t(crc >> (8 * i))) return false;
    }
    return true;
}

// The caller owns the validated storage and keeps it unchanged while active.
// Passing nullptr restores the built-in theme before releasing that storage.
inline void apply(const uint8_t* storage) {
    detail::active = storage;
}

inline const char* name() {
    return reinterpret_cast<const char*>(detail::header() + 4);
}

// LCD_BACKLIGHT is an expander bit. Dim every displayed RGB565 color
// (including custom sprites) without changing the theme or its validation.
inline bool dim = false;

inline uint16_t color(int index) {
    const uint16_t value = index >= 1 && index <= 15 ? detail::rgb(detail::header(), index) : 0;
    return dim ? (value & 0xf7de) >> 1 : value;
}

namespace detail {

// Combine consecutive pixels of one color into a single display operation.
template<typename Canvas>
void drawTile(Canvas& c, int x, int y, int offset, int width) {
    for (int row = 0; row < width; ++row, offset += width) {
        int start = 0;
        int ink = pixel(offset);
        for (int col = 1; col <= width; ++col) {
            const int next = col < width ? pixel(offset + col) : 0;
            if (next == ink) continue;
            if (ink) c.fillRect(x + start, y + row, col - start, 1, color(ink));
            start = col;
            ink = next;
        }
    }
}

// A v1 theme can fill the entire 80 px tile. Keep all animated marks
// within that same tile, including on the direct display path.
template<typename Canvas>
void drawEffect(Canvas& c, int x, int y, Pose pose, int frame) {
    constexpr uint8_t star[]{8, 8, 28, 127, 28, 8, 8};
    constexpr uint8_t moon[]{28, 14, 7, 7, 71, 62, 28};
    constexpr uint8_t spark[]{4, 8, 16, 8, 4, 8, 16};
    constexpr uint8_t turn[]{8, 28, 63, 92, 72, 64, 62};
    constexpr uint8_t tick[]{0, 64, 96, 49, 27, 14, 4};
    constexpr uint8_t clock[]{127, 34, 20, 8, 20, 42, 127};
    constexpr uint8_t crown[]{8, 73, 93, 127, 62, 0, 62};
    constexpr uint8_t brush[]{96, 112, 56, 20, 14, 14, 7};
    constexpr uint8_t drop[]{8, 8, 28, 62, 54, 62, 28};
    const auto mark = [&](const uint8_t* rows, int left, int top, int ink) {
        for (int j = 0; j < 7; ++j) {
            for (int i = 0; i < 7; ++i) {
                if (rows[j] & (1 << i))
                    c.fillRect(x + left + 2 * i, y + top + 2 * j, 2, 2, color(ink));
            }
        }
    };
    const int bob = frame == 3 ? 2 : frame * 2;
    switch (pose) {
    case Pose::Shake:
        mark(spark, frame % 2 * 4, 20, 5);
        mark(spark, 66 - frame % 2 * 4, 20, 5);
        break;
    case Pose::Flip: mark(turn, 6 + frame * 18, 8 - bob, 5); break;
    case Pose::Success: mark(tick, 56, 8 - bob, 5); break;
    case Pose::Focus: mark(clock, 7, 6 + bob, 5); break;
    case Pose::Win: mark(crown, 33, 5 - bob, 5); break;
    case Pose::Paint: mark(brush, 58 - bob, 4 + bob, 4 + frame % 3); break;
    case Pose::Miss: mark(drop, 60, 3 + frame * 5, 6); break;
    case Pose::Meteor:
        mark(star, 64 - frame * 19, 2 + frame * 5, 5);
        mark(star, 55 - frame * 10, 4, 6);
        break;
    case Pose::Night:
        mark(moon, 4, 4 + bob, 5);
        mark(star, 32 + frame * 10, 1, 6);
        mark(star, 65, 17 + bob, 4);
        break;
    default: break;
    }
}

} // namespace detail

template<typename Canvas>
void drawSprite(Canvas& c, int x, int y, Pose pose, uint8_t frame) {
    if (frame >= 4) return;
    auto base = pose;
    if (pose >= Pose::Shake && pose <= Pose::Night) {
        constexpr Pose bases[]{Pose::Run, Pose::Wake, Pose::Happy, Pose::Blink, Pose::Howl,
                               Pose::Happy, Pose::Tired, Pose::Run, Pose::Doze};
        base = bases[int(pose) - int(Pose::Shake)];
    }
    if (base < Pose::Idle || base > Pose::Run) return;
    const int id = detail::header()[detail::animations + int(base) * 4 + frame];
    detail::drawTile(c, x, y, id * detail::spritePixels, 80);
    if (base != pose) detail::drawEffect(c, x, y, pose, frame);
}

// Half-size themed pose for the radio display. Add ears independently
// of the animation table so even a single-pose theme reacts to peaks.
template<typename Canvas>
void drawListener(Canvas& c, int x, int y, bool alert) {
    const auto pose = alert ? Pose::Wake : Pose::Idle;
    const int id = detail::header()[detail::animations + int(pose) * 4];
    // If a thin drawing disappears, try each other pixel in the 2×2 blocks.
    for (int start : {81, 80, 1, 0}) {
        bool visible = false;
        for (int row = 0; row < 40; ++row) {
            const int offset = id * detail::spritePixels + start + row * 160;
            for (int col = 0; col < 40; ++col) {
                const int ink = detail::pixel(offset + 2 * col);
                if (!ink) continue;
                c.fillRect(x + col, y + row, 1, 1, color(ink));
                visible = true;
            }
        }
        if (visible) break;
    }
    if (!alert) return;
    for (int ear : {22, 29}) {
        for (int row = 0; row <= 10; ++row) {
            const int half = row / 4;
            c.fillRect(x + ear - half, y + 8 + row, 1 + 2 * half, 1, color(4));
            if (row >= 6 && row <= 9) c.fillRect(x + ear, y + 8 + row, 1, 1, color(5));
        }
    }
}

template<typename Canvas>
void drawIcon(Canvas& c, int x, int y, int index) {
    if (index < 0 || index >= 8) return;
    detail::drawTile(c, x, y, detail::iconsStart + index * detail::iconPixels, 16);
}

} // namespace wolfy::theme
