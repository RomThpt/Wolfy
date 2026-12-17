#include "Theme.h"

#include <cassert>
#include <cstdio>
#include <cstring>

using namespace wolfy;

struct Canvas {
    uint16_t pixels[80 * 80] = {};
    int width;
    int count = 0;
    int bottom = 0;

    explicit Canvas(int size) : width(size) {}

    void fillRect(int x, int y, int w, int h, uint16_t ink) {
        x -= 9;
        y -= 14;
        assert(x >= 0 && x + w <= width && w > 0);
        assert(y >= 0 && y < width && h == 1);
        for (int i = 0; i < w; ++i) {
            assert(!pixels[y * width + x + i]);
            pixels[y * width + x + i] = ink;
        }
        count += w;
        if (y > bottom) bottom = y;
    }
};

// Reconstruct a v1 export from the built-in bitmaps for standalone tests.
static uint8_t bytes[theme::size];

static void seal() {
    const auto crc = theme::detail::crc32(bytes, sizeof bytes - 4);
    for (int i = 0; i < 4; ++i) bytes[52320 + i] = crc >> (8 * i);
}

static void evergreen() {
    theme::apply(nullptr);
    memcpy(bytes, theme::detail::evergreenHeader, 96);
    for (int i = 0; i < 52224; ++i) {
        bytes[96 + i] = theme::detail::pixel(i * 2) << 4 | theme::detail::pixel(i * 2 + 1);
    }
    seal();
    assert(theme::valid(bytes, sizeof bytes));
}

static void rendering() {
    assert(!strcmp(theme::name(), "Evergreen"));
    assert(theme::color(1) == 0x00a2 && theme::color(4) == 0x6fb5);
    assert(theme::color(0) == 0 && theme::color(16) == 0);
    unsigned seen = 0;
    for (int i = 0; i < 36; ++i) {
        const auto pose = Pose(i / 4);
        const int frame = i % 4;
        Canvas builtin(80), imported(80);
        theme::apply(nullptr);
        theme::drawSprite(builtin, 9, 14, pose, frame);
        assert(builtin.count > 0);
        assert(builtin.bottom == (pose == Pose::Run && frame == 1 ? 66 : 70));
        for (int p = 0; p < 80 * 8; ++p) assert(!builtin.pixels[p]);
        theme::apply(bytes);
        theme::drawSprite(imported, 9, 14, pose, frame);
        assert(!memcmp(builtin.pixels, imported.pixels, sizeof builtin.pixels));
        seen |= 1u << bytes[58 + i];
    }
    assert(seen == 0xffff);
    for (int i = 0; i < 8; ++i) {
        Canvas builtin(16), imported(16);
        theme::apply(nullptr);
        theme::drawIcon(builtin, 9, 14, i);
        assert(builtin.count > 0);
        theme::apply(bytes);
        theme::drawIcon(imported, 9, 14, i);
        assert(!memcmp(builtin.pixels, imported.pixels, sizeof builtin.pixels));
    }
    Canvas invalid(16);
    theme::drawSprite(invalid, 9, 14, Pose::Run, 4);
    theme::drawSprite(invalid, 9, 14, Pose(9), 0);
    theme::drawIcon(invalid, 9, 14, -1);
    theme::drawIcon(invalid, 9, 14, 8);
    assert(invalid.count == 0);
    theme::apply(nullptr);
}

static void validation() {
    assert(!theme::valid(nullptr, sizeof bytes));
    assert(!theme::valid(bytes, sizeof bytes - 1));
    assert(!theme::valid(bytes, sizeof bytes + 1));
    bytes[1000] ^= 1;
    assert(!theme::valid(bytes, sizeof bytes));

    auto reject = [] {
        seal();
        assert(!theme::valid(bytes, sizeof bytes));
        evergreen();
    };
    bytes[3] = '2';
    reject();
    bytes[4] = 127;
    reject();
    bytes[5] = 0;
    reject();
    memset(bytes + 4, ' ', 23);
    reject();
    memset(bytes + 4, 'x', 24);
    reject();
    bytes[94] = 1;
    reject();
    bytes[93] = 16;
    reject();
    memset(bytes + 96 + 15 * 3200, 0, 3200);
    reject();
    memset(bytes + 51296 + 7 * 128, 0, 128);
    reject();
    for (int bg = 0; bg < 3; ++bg) {
        for (int fg = 3; fg < 6; ++fg) {
            memcpy(bytes + 28 + fg * 2, bytes + 28 + bg * 2, 2);
            reject();
        }
    }

    // On black, RGB565 0x02e2 and 0x02e0 have luma 55 and 54.
    memset(bytes + 28, 0, 6);
    bytes[34] = 0xe2;
    bytes[35] = 0x02;
    seal();
    assert(theme::valid(bytes, sizeof bytes));
    bytes[34] = 0xe0;
    reject();

    memset(bytes + 4, 'x', 23);
    bytes[58] = 15;
    bytes[96 + 15 * 3200] = 0x2f;
    bytes[52319] = 0x50;
    seal();
    assert(theme::valid(bytes, sizeof bytes));
    theme::apply(bytes);
    assert(strlen(theme::name()) == 23);
    Canvas sprite(80), icon(16);
    theme::drawSprite(sprite, 9, 14, Pose::Idle, 0);
    assert(sprite.pixels[0] == 0x0923 && sprite.pixels[1] == 0xfcaf);
    theme::drawIcon(icon, 9, 14, 7);
    assert(icon.pixels[254] == 0xeffe && !icon.pixels[255]);
    theme::apply(nullptr);
}

int main(int argc, char** argv) {
    evergreen();
    if (argc == 2) {
        // Optionally check the actual export from the theme packer.
        FILE* file = fopen(argv[1], "rb");
        assert(file);
        for (auto byte : bytes) assert(fgetc(file) == byte);
        assert(fgetc(file) == EOF && !ferror(file));
        fclose(file);
    }
    rendering();
    validation();
}
