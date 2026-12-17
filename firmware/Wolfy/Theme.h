#pragma once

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

inline uint16_t color(int index) {
    return index >= 1 && index <= 15 ? detail::rgb(detail::header(), index) : 0;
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

} // namespace detail

template<typename Canvas>
void drawSprite(Canvas& c, int x, int y, Pose pose, uint8_t frame) {
    if (pose < Pose::Idle || pose > Pose::Run || frame >= 4) return;
    const int id = detail::header()[detail::animations + int(pose) * 4 + frame];
    detail::drawTile(c, x, y, id * detail::spritePixels, 80);
}

template<typename Canvas>
void drawIcon(Canvas& c, int x, int y, int index) {
    if (index < 0 || index >= 8) return;
    detail::drawTile(c, x, y, detail::iconsStart + index * detail::iconPixels, 16);
}

} // namespace wolfy::theme
