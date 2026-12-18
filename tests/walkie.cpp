#include <cassert>
#include <string>
#include <vector>
#include "WalkieApp.h"

using namespace wolfy;

static void packets() {
    WalkiePeer a, b;
    WalkiePeer::Packet first, second;
    assert(!a.start(0, 9) && !a.start(9, 0) && !a.start(9, 9));
    assert(!a.compose("Ready", 5, first));
    assert(a.start(0x10a, 0xb01) && b.start(0xb01, 0x10a));
    assert(!a.compose(nullptr, 1, first));
    for (const char* text : {"", " ", "two\nlines", "012345678901234567890", "\x7f", "\xff"})
        assert(!a.compose(text, std::strlen(text), first) && first.length == 0);
    assert(!a.compose("A\0B", 3, first));
    assert(a.compose("12345678901234567890", 20, first));
    assert(first.length == sizeof first.bytes && first.bytes[7] == 1);
    assert(!a.receive(first.bytes, first.length));
    WalkiePeer third;
    assert(third.start(0xb01, 0x20a) && !third.receive(first.bytes, first.length));
    assert(third.start(0xc01, 0x10a) && !third.receive(first.bytes, first.length));
    assert(!b.receive(nullptr, 12) && !b.receive(first.bytes, first.length + 1));
    for (size_t i = 0; i < first.length; ++i) {
        auto damaged = first;
        damaged.bytes[i] ^= 1;
        assert(!b.receive(damaged.bytes, damaged.length));
        assert(!b.receive(first.bytes, i));
    }
    assert(!*b.inbox() && b.receive(first.bytes, first.length));
    assert(!std::strcmp(b.inbox(), "12345678901234567890"));
    assert(!b.receive(first.bytes, first.length));
    assert(a.compose("B", 1, second));
    assert(b.receive(second.bytes, second.length));
    assert(!b.receive(first.bytes, first.length) && !std::strcmp(b.inbox(), "B"));
    assert(b.compose("Reply", 5, second) && a.receive(second.bytes, second.length));
    assert(!std::strcmp(a.inbox(), "Reply"));
    for (unsigned seq = 3; seq <= UINT16_MAX; ++seq) assert(a.compose("X", 1, second));
    assert(b.receive(second.bytes, second.length));
    assert(!a.compose("Y", 1, second) && !second.length);
}

struct Canvas {
    float size = 0;
    std::string labels;
    std::vector<Rect> bounds;
    int selected = -1;
    bool active = false;
    void setTextSize(float s) { size = s; }
    void setTextColor(uint16_t) {}
    void drawString(const char* label, int x, int y) {
        const Rect r{x, y, int(std::strlen(label) * 6 * size), int(8 * size)};
        assert(x >= 0 && x + r.w <= 240 && y >= 32 && y + r.h <= 135);
        for (auto other : bounds)
            assert(x + r.w <= other.x || other.x + other.w <= x ||
                   y + r.h <= other.y || other.y + other.h <= y);
        bounds.push_back(r);
        labels += label;
        labels += '|';
    }
    void fillRoundRect(int x, int y, int w, int h, int radius, uint16_t color) {
        assert(x >= 0 && x + w <= 240 && y >= 32 && y + h <= 135);
        if (radius != 8 || color != ui::amber) return;
        const auto d = active ? WalkieApp::demoDescriptor : WalkieApp::descriptor;
        for (int i = 0; i < d.count; ++i)
            if (d.controls[i].contains(x, y)) selected = i;
    }
};

static void demo() {
    struct { WalkieDevice walkie; } devices;
    NativeRegistry<WalkieApp> registry;
    auto& app = registry.get<WalkieApp>();
    uint32_t now = UINT32_MAX - 1000;
    auto tick = [&](int control, const char* status = "Off") {
        return registry.update(0, now, control, devices, status);
    };
    auto shows = [&](const char* text) {
        const auto desc = app.active() ? WalkieApp::demoDescriptor : WalkieApp::descriptor;
        for (int focus = 0; focus < desc.count; ++focus) {
            Canvas c;
            c.active = app.active();
            registry.render(0, c, focus);
            assert(c.selected == focus && c.labels.find(text) != std::string::npos);
        }
    };
    assert(!devices.walkie.send(false, "X", 1));
    const int start = WalkieApp::demoControl;
    assert(tick(start) && !app.active() && !tick(0)); // Entry consumes a held gesture.
    shows("Meshtastic|Private Chat|Radio Settings|Local Demo");
    assert(tick(start, "Stopping") && !app.active());
    assert(tick(start) && app.active() && !tick(-1));
    shows("A > B");
    assert(tick(2) && !*devices.walkie.inbox(true));
    assert(tick(3));
    shows("Sent locally");
    assert(!std::strcmp(devices.walkie.inbox(true), "On my way"));
    assert(tick(1));
    shows("In|On my way|Out|Ready");
    for (int i = 0; i < 5; ++i) assert(tick(7));
    assert(tick(3) && !*devices.walkie.inbox(false));
    shows("Check text");
    assert(tick(4) && tick(6) && tick(5) && tick(6));
    for (int i = 0; i < 19; ++i) assert(tick(6));
    shows("Full");
    assert(tick(3) && tick(1));
    shows("In|!AAAAAAAAAAAAAAAAAAA|");
    now += 59999;
    assert(!tick(-1));
    ++now;
    assert(tick(3) && !app.active());
    shows("Timed out");
    assert(!*devices.walkie.inbox(true) && !*devices.walkie.inbox(false));
    assert(tick(start) && tick(3) && tick(0) && !app.active());
    shows("Stopped");
    for (int cycle = 0; cycle < 50; ++cycle) {
        assert(tick(start) && tick(3) && app.active());
        assert(registry.update(-1, now, 3, devices, "Off"));
        assert(!*devices.walkie.inbox(true) && !app.active());
        assert(tick(start) && !app.active());
    }
}

int main() {
    packets();
    demo();
}
