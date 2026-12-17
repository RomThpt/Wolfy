#include <cassert>
#include <string>
#include <vector>
#include "ScopeApp.h"
#include "SensorsApp.h"

using namespace wolfy;

struct PortsFake {
    struct Hat { std::optional<int> d2, d3; };
    Hat pair{0, 4095};
    int samples = 0;
    Hat hat() { ++samples; return pair; }

    int address = 0x48, id = 0xA117, config = 0x2000, raw = 25 * 128 + 64, error = -1;
    std::vector<int> reads;
    bool read(uint8_t addr, uint8_t reg, uint8_t* bytes, size_t count) {
        assert(addr == address && addr != 0x49 && count == 2);
        assert(reg == 0x0F || reg == 0x01 || reg == 0x00);
        reads.push_back(reg);
        if (reg == error) return false;
        const uint16_t word = reg == 0x0F ? id : reg == 1 ? config : raw;
        bytes[0] = word >> 8;
        bytes[1] = word & 255;
        return true;
    }
};

struct Canvas {
    float scale = 1;
    int traces = 0;
    std::vector<std::string> labels;
    std::vector<Rect> bounds;
    Rect outline{};

    void setTextSize(float size) { scale = size; }
    void setTextColor(uint16_t) {}
    void fillRect(int x, int y, int w, int h, uint16_t ink) {
        assert(x >= 0 && y >= 32 && w > 0 && h > 0 && x + w <= 240 && y + h <= 135);
        if (ink == ui::mint) {
            assert(x >= 36 && x + w <= 164 && y >= 56 && y + h <= 115);
            ++traces;
        }
    }
    void fillRoundRect(int x, int y, int w, int h, int r, uint16_t ink) {
        assert(x >= 170 && x + w <= 240 && y >= 32 && y + h <= 135);
        if (r == 8 && ink == ui::amber) {
            assert(!outline.w);
            outline = {x, y, w, h};
        }
    }
    void drawString(const char* label, int x, int y) {
        const int w = int(std::strlen(label)) * int(6 * scale);
        const int h = int(8 * scale);
        assert(x >= 0 && y >= 32 && x + w <= 240 && y + h <= 135);
        for (auto r : bounds)
            assert(x + w <= r.x || r.x + r.w <= x || y + h <= r.y || r.y + r.h <= y);
        bounds.push_back({x, y, w, h});
        labels.emplace_back(label);
    }
    bool has(const char* label) const {
        for (const auto& text : labels) if (text == label) return true;
        return false;
    }
};

struct Suite {
    PortsFake ports;
    NativeRegistry<ScopeApp, SensorsApp> apps;
    int index = -1;
    uint32_t now = UINT32_MAX - 25;
    bool poll(uint32_t delta, int pressed = -1) {
        now += delta;
        return apps.update(index, now, pressed, *this, "Off");
    }
    void open(int app) {
        index = app;
        assert(poll(0, 0)); // A stale release on entry must be consumed.
    }
    Canvas view(int focus = 0) {
        Canvas c;
        apps.render(index, c, focus);
        const auto target = apps.descriptors[index].controls[focus];
        assert(target.x == c.outline.x && target.y == c.outline.y &&
               target.w == c.outline.w && target.h == c.outline.h);
        return c;
    }
};

static void scope() {
    Suite s;
    auto& app = s.apps.get<ScopeApp>();
    auto& p = s.ports;
    s.open(0);
    assert(!app.active() && !app.size() && s.view().has("Start"));
    s.poll(0, 0);
    assert(app.active() && app.sample(0) == 0 && s.view().has("Live"));
    assert(!s.poll(49) && p.samples == 1);
    p.pair = {{}, 5000};
    assert(s.poll(1) && !app.sample(1) && s.view().has("ADC error"));
    p.pair = {4095, 0};
    s.poll(50);
    assert(s.view().traces == 2); // No line across a gap.
    s.poll(50, 0);
    assert(!app.active() && s.view().has("Held") && app.size() == 3);
    s.poll(500, 1);
    assert(app.sample(0) == 4095 && !app.sample(1) && app.sample(2) == 0);
    assert(s.view(1).has("D3") && p.samples == 3);
    s.poll(0, 1);
    s.poll(0, 2);
    s.poll(0, 0);
    assert(app.size() == 1 && s.view(2).has("4032") && s.view().has("4095"));
    for (int i = 0; i < 100; ++i) {
        p.pair.d2 = i;
        s.poll(50);
    }
    assert(app.size() == 64 && app.sample(0) == 36 && app.sample(63) == 99);
    assert(!app.sample(-1) && !app.sample(64));
    assert(s.view().traces == 127 && s.view().has("127"));
    s.poll(2000);
    assert(app.sample(0) == 37); // A long gap never creates synthetic conversions.
    s.open(-1);
    assert(!app.active() && app.size() == 0);
    const int count = p.samples;
    s.open(0);
    assert(!s.poll(500) && p.samples == count && p.reads.empty());
}

static void sensors() {
    Suite s;
    auto& app = s.apps.get<SensorsApp>();
    auto& p = s.ports;
    s.open(1);
    assert(!app.active() && s.view().has("Ready") && p.reads.empty());
    s.poll(0, 0);
    assert((p.reads == std::vector<int>{15, 1, 0}));
    assert(s.view().has("TMP117") && s.view().has("25.50 C"));
    assert(!s.poll(1099) && p.reads.size() == 3);
    p.raw = -128;
    assert(s.poll(1) && s.view().has("-1.00 C"));
    p.config = 0;
    assert(s.poll(1100) && s.view().has("Waiting") && !s.view().has("-1.00 C"));
    assert(p.reads.size() == 8);
    p.config = 0x2000;
    p.raw = 0x8000;
    assert(s.poll(1100) && !app.active() && s.view().has("Range error"));
    p.id = 0x0116; // TMP116 uses all 16 ID bits.
    p.reads.clear();
    s.poll(0, 0);
    assert(s.view().has("Unknown ID") && !app.active() && p.reads.size() == 1);
    for (int reg : {15, 1, 0}) {
        p.id = 0x1116;
        p.error = reg;
        s.poll(0, 0);
        assert(!app.active() && s.view().has(reg == 15 ? "ID error" : "Read error"));
        assert(!s.poll(2000));
    }
    p.error = -1;
    p.raw = -55 * 128;
    for (int next : {0x4A, 0x4B, 0x48}) {
        p.address = next;
        p.reads.clear();
        s.poll(1100, 2);
        assert(!app.active() && p.reads.empty());
        s.poll(0, 0);
        assert(s.view(2).has("TMP116") && s.view().has("-55.00 C"));
    }
    p.raw = 126 * 128;
    assert(s.poll(1100) && !app.active() && s.view().has("Range error"));
    p.id = 0x0117;
    s.poll(0, 0);
    assert(s.view().has("126.00 C"));
    p.reads.clear();
    s.poll(1100, 1);
    assert(s.view(1).has("Ready") && !s.poll(5000) && p.reads.empty());
    s.poll(0, 0);
    s.open(-1);
    assert(!app.active() && !s.poll(5000) && p.reads.size() == 3 && !p.samples);
}

int main() {
    scope();
    sensors();
    Suite s;
    for (int i = 0; i < 50; ++i) {
        s.open(0);
        s.open(1);
        s.open(-1);
    }
    assert(!s.ports.samples && s.ports.reads.empty());
}
