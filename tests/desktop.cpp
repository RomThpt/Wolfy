#include "DesktopView.h"

#include <cassert>
#include <string>
#include <vector>

using namespace wolfy;

struct Canvas {
    struct Text { std::string value; Rect bounds; uint16_t ink; };
    std::vector<Text> labels;
    uint16_t pixels[135][240]{};
    uint16_t ink = 0;
    float size = 1;

    void fillScreen(uint16_t color) {
        labels.clear();
        fillRect(0, 0, 240, 135, color);
    }
    void fillRect(int x, int y, int w, int h, uint16_t color) {
        assert(x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= 240 && y + h <= 135);
        for (int j = y; j < y + h; ++j) {
            for (int i = x; i < x + w; ++i) pixels[j][i] = color;
        }
    }
    void fillRoundRect(int x, int y, int w, int h, int, uint16_t color) {
        fillRect(x, y, w, h, color);
    }
    void setTextSize(float scale) { size = scale; }
    void setTextColor(uint16_t color) { ink = color; }
    void drawString(const char* value, int x, int y) {
        Rect r{x, y, int(std::strlen(value)) * int(6 * size), int(8 * size)};
        assert(x >= 0 && y >= 0 && x + r.w <= 240 && y + r.h <= 135);
        for (const auto& text : labels) {
            const Rect b = text.bounds;
            assert(x + r.w <= b.x || b.x + b.w <= x || y + r.h <= b.y || b.y + b.h <= y);
        }
        labels.push_back({value, r, ink});
    }

    bool has(const char* value, Rect area, uint16_t color = ui::white) const {
        for (const auto& t : labels) {
            const Rect r = t.bounds;
            if (t.value == value && t.ink == color && area.contains(r.x, r.y) &&
                area.contains(r.x + r.w - 1, r.y + r.h - 1)) return true;
        }
        return false;
    }
};

static void desktop() {
    Canvas c;
    Companion wolf;
    wolf.enter(0);
    for (int i = 0; i < 4; ++i) {
        wolf.update(250 * i, 100, false);
        ui::desktop(c, wolf, 1439, "100%", false, i);
        assert(c.has("23:59", layout::header) && c.has("100%", layout::battery));
        assert(c.has("Menu", layout::desktop[0], i == 0 ? ui::background : ui::white));
        assert(c.has("Favorites", layout::desktop[1], i == 1 ? ui::background : ui::white));
        assert((c.pixels[50][101] == ui::amber) == (i == 2));
        assert((c.pixels[16][184] == ui::amber) == (i == 3));
        if (i == 2) {
            // The widest battery label must have a clear background.
            for (int y = 12; y < 20; ++y)
                for (int x = 185; x < 209; ++x) assert(c.pixels[y][x] == ui::background);
        }
        assert((c.pixels[72][67] == theme::color(14)) == (i == 0));
    }
    wolf.update(1000, -1, true);
    ui::desktop(c, wolf, -1, "-", false);
    assert(c.has("--:--", layout::header) && c.has("?", layout::battery));
    assert(c.pixels[8][170] == ui::mint);
    ui::desktop(c, wolf, 0, "0%", true);
    assert(c.has("00:00", layout::header) && c.has("Stopping", layout::battery, ui::amber));
    assert(!c.has("0%", layout::battery) && c.pixels[8][170] == ui::background);
}

static void scrolling() {
    Canvas c;
    constexpr int count = std::size(ui::categories);
    for (int focus = 0; focus < count; ++focus) {
        ui::menu(c, "Menu", focus, count, [](int i) { return ui::categories[i]; },
                 "83%", false, true);
        assert(c.has("< Back", layout::back) && c.has("83%", layout::battery));
        const int first = layout::menuFirst(focus, count);
        assert(first <= focus && focus < first + layout::visibleRows);
        assert(layout::menuHit(100, 32, focus, count) == -1);
        for (int i = 0; i < layout::visibleRows; ++i) {
            const auto r = layout::menuRows[i];
            const bool active = i + first == focus;
            assert(layout::menuHit(r.x, r.y, focus, count) == first + i);
            assert(layout::menuHit(r.x + r.w - 1, r.y + r.h - 1, focus, count) == first + i);
            assert(layout::menuHit(r.x, r.y + r.h, focus, count) == -1);
            assert(c.has(ui::categories[first + i], r, active ? ui::background : ui::white));
            assert(c.has(">", r, ui::background) == active);
        }
    }
    assert(c.pixels[130][233] == ui::amber);
    assert(layout::menuHit(10, 102, 1, 2) == -1);
    assert(layout::menuHit(10, 102, 9, 10) == 9);
}

static void customArt() {
    // All pixels are opaque, including the corners. The second idle frame
    // and each of the eight icons use distinct theme indices.
    uint8_t bytes[theme::size];
    std::memcpy(bytes, theme::detail::evergreenHeader, 96);
    std::memset(bytes + 96, 0x44, sizeof bytes - 96);
    std::memset(bytes + 96 + 3200, 0x55, 3200);
    for (int i = 0; i < 8; ++i)
        std::memset(bytes + 96 + 16 * 3200 + 128 * i, 0x11 * (4 + i), 128);
    const auto crc = theme::detail::crc32(bytes, sizeof bytes - 4);
    for (int i = 0; i < 4; ++i) bytes[sizeof bytes - 4 + i] = crc >> (8 * i);
    assert(theme::valid(bytes, sizeof bytes));
    theme::apply(bytes);
    theme::dim = true;
    ui::palette = {};
    Canvas c;
    Companion wolf;
    wolf.enter(0);
    for (int frame : {0, 2}) {
        wolf.update(frame * 250, 50, false);
        ui::desktop(c, wolf, 0, "50%", false, 2);
        constexpr auto r = layout::desktop[2];
        for (int y = r.y; y < r.y + r.h; ++y)
            for (int x = r.x; x < r.x + r.w; ++x)
                assert(c.pixels[y][x] == theme::color(frame ? 5 : 4));
    }
    for (int i = 0; i < 8; ++i) {
        ui::menu(c, "Settings", 0, 2, [](int) { return "Radio Settings"; }, "50%", false,
                 false, [i](int row) { return row ? 8 : i; });
        const auto r = layout::menuRows[0];
        assert(c.has("Radio Settings", r, ui::background));
        assert(c.pixels[r.y + 8][r.x + 11] == theme::color(4 + i));
        assert(c.pixels[r.y + 23][r.x + 26] == theme::color(4 + i));
    }
    theme::apply(nullptr);
    theme::dim = false;
    ui::palette = {};
}

int main() {
    desktop();
    scrolling();
    customArt();
}
