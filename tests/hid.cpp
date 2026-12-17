#include <cassert>
#include <string>
#include <vector>
#include "HidApp.h"

using namespace wolfy;

struct Fixture {
    struct FakeHid {
        int starts = 0, stops = 0, key = -1;
        bool canStart = true, canStop = true, canSend = true, pointer = false;
        HidLink status = HidLink::Waiting;
        std::vector<int> sent;

        bool start(bool mouse) {
            ++starts;
            pointer = mouse;
            return canStart;
        }
        bool stop() { ++stops; return canStop; }
        HidLink link() const { return status; }
        int passkey() const { return key; }
        uint16_t peer() const { return 0xabcd; }
        bool mouse(int8_t x, int8_t y, uint8_t buttons) {
            assert(pointer);
            sent.insert(sent.end(), {x, y, buttons});
            return canSend;
        }
        bool media(uint8_t buttons) {
            assert(!pointer);
            sent.push_back(buttons);
            return canSend;
        }
    } hid;
};

struct Canvas {
    Rect box{4, 33, 232, 30};
    float size = 0;
    int outlines = 0;
    std::vector<std::string> labels;
    void setTextSize(float scale) { size = scale; }
    void setTextColor(uint16_t) {}
    void fillRoundRect(int x, int y, int w, int h, int radius, uint16_t color) {
        if (radius == 8) box = {x, y, w, h};
        if (color == ui::amber) ++outlines;
    }
    void drawString(const char* label, int x, int y) {
        assert(box.contains(x, y));
        assert(box.contains(x + int(std::strlen(label)) * int(6 * size) - 1, y + int(8 * size) - 1));
        labels.emplace_back(label);
    }
};

template<class App>
static auto view(const App& app) {
    Canvas c;
    app.render(c, App::descriptor.count - 1);
    assert(c.outlines == 1 && int(c.labels.size()) == App::descriptor.count + 1);
    return c.labels;
}

template<class App>
static void enable(App& app, Fixture& devices, uint32_t now) {
    auto& h = devices.hid;
    h.status = HidLink::Waiting;
    assert(app.update(now, 0, devices, "Off") && app.active());
    assert(view(app)[0] == "Find Wolfy HID  120s");
    h.key = 42;
    assert(app.update(now, 1, devices, "BLE"));
    assert(view(app)[0] == "Enter 000042 on host");
    h.status = HidLink::Ready;
    assert(app.update(now, 1, devices, "BLE") && app.ready() && !app.pointing());
    assert(view(app)[0] == "Paired ABCD  120s");
    app.update(now, 2, devices, "BLE");
    assert(app.ready());
    assert(app.update(now, 1, devices, "BLE") && !app.ready());
    assert(h.sent.empty());
}

static void lifecycle() {
    Fixture devices;
    auto& h = devices.hid;
    NativeRegistry<AirMouseApp, MediaApp> apps;
    auto& mouse = apps.get<AirMouseApp>();
    auto& media = apps.get<MediaApp>();
    assert(apps.update(0, 0, 0, devices, "Off"));
    assert(view(mouse)[1] == "Pair");
    assert(!apps.update(0, 0, 0, devices, "BLE"));
    assert(!apps.update(0, 0, 0, devices, "Stopping"));
    assert(!apps.update(0, 0, 1, devices, "Off"));
    assert(h.starts == 0 && h.stops == 0);
    for (int i = 0; i < 50; ++i) {
        apps.update(0, i, 0, devices, "Off");
        apps.update(0, i, 0, devices, "BLE");
        assert(!mouse.active());
    }
    assert(h.starts == 50 && h.stops == 50 && h.sent.empty());
    h.canStart = h.canStop = false;
    assert(apps.update(0, 51, 0, devices, "Off"));
    assert(mouse.stopping() && view(mouse)[0] == "Stopping BLE");
    apps.update(-1, 52, -1, devices, "Stopping");
    assert(!mouse.retry(h) && mouse.stopping());
    h.canStart = h.canStop = true;
    assert(mouse.retry(h) && !mouse.retry(h));
    assert(apps.update(1, 53, 0, devices, "Off") && h.starts == 51);
    enable(media, devices, 54);
    h.canStop = false;
    apps.update(-1, 55, -1, devices, "BLE");
    assert(!media.active() && media.stopping());
    apps.update(1, 56, 0, devices, "Stopping");
    assert(!media.active() && h.starts == 52 && h.sent.empty());
    h.canStop = true;
    assert(media.retry(h));
}

static void mediaKeys() {
    Fixture devices;
    auto& h = devices.hid;
    MediaApp app;
    const uint32_t start = UINT32_MAX - 100;
    enable(app, devices, start);
    assert(view(app)[2] == "Play/Pause");
    for (int pressed : {1, -1, 2, -1, 3, 4}) app.update(start, pressed, devices, "BLE");
    app.update(start + MediaApp::limitMs, 1, devices, "BLE");
    assert(!app.active() && h.stops == 1 && view(app)[0] == "Timed out");
    assert(h.sent == std::vector<int>({1, 0, 2, 0, 4, 0}));
    h.sent.clear();
    enable(app, devices, 0);
    h.status = HidLink::Waiting; // Subscription or encryption dropped.
    app.update(1, 1, devices, "BLE");
    assert(h.sent.empty() && !app.active() && view(app)[0] == "BLE failed");
    enable(app, devices, 2);
    h.status = HidLink::Lost;
    app.update(3, 1, devices, "BLE");
    assert(!app.active() && h.sent.empty());
    enable(app, devices, 4);
    h.canSend = false;
    app.update(5, 1, devices, "BLE");
    assert(!app.active() && h.stops == 4);
}

static void pointer() {
    Fixture devices;
    auto& h = devices.hid;
    AirMouseApp app;
    assert(!app.point(0, 50, 50, h));
    enable(app, devices, 1);
    assert(view(app)[3] == "Right" && app.pointing());
    app.point(21, 4.9f, -4.9f, h);
    app.point(41, 500, -500, h);
    app.point(61, 10, -5, h);
    app.update(81, 1, devices, "BLE");
    app.update(101, 2, devices, "BLE");
    app.update(311, 2, devices, "BLE");
    assert(!app.pointing() && view(app)[0] == "Gyro unavailable");
    assert(h.sent == std::vector<int>({32,-32,0, 2,-1,0, 0,0,1, 0,0,0, 0,0,2, 0,0,0}));
    h.sent.clear();
    enable(app, devices, 320);
    assert(app.point(340, NAN, 0, h) && !app.active());
    enable(app, devices, 360);
    assert(app.unavailable(h) && !app.active());
    enable(app, devices, 380);
    app.leave(devices);
    app.point(400, 50, 50, h);
    assert(!app.active() && h.sent.empty() && h.stops == 4);
}

int main() {
    lifecycle();
    mediaKeys();
    pointer();
}
