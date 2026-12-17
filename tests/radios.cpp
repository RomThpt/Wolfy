#include "RadioView.h"

#include <cassert>
#include <string>

using namespace wolfy;

struct Device {
    RadioMode mode = RadioMode::Off;
    bool failStart = false, failRead = false, failStop = false;
    int starts = 0, reads = 0, stops = 0;
    int dbm = -128;

    bool start(RadioMode next) {
        assert(mode == RadioMode::Off && next != RadioMode::Off);
        mode = next;
        ++starts;
        return !failStart;
    }

    bool read(int& value) {
        assert(mode != RadioMode::Off);
        ++reads;
        value = dbm;
        return !failRead;
    }

    bool stop() {
        assert(mode != RadioMode::Off);
        ++stops;
        if (!failStop) mode = RadioMode::Off;
        return !failStop;
    }
};

struct Canvas {
    float scale = 1;
    std::string labels;
    void setTextSize(float size) { scale = size; }
    void setTextColor(uint16_t) {}
    void fillRoundRect(int, int, int, int, int, uint16_t) {}
    void drawString(const char* label, int x, int y) {
        assert(y >= 32 && y + 8 * scale <= 135);
        assert(x >= 4 && x + 6 * scale * std::strlen(label) <= (x < 170 ? 166 : 236));
        labels += label;
    }
};

static bool shows(const Radios& app, const char* text) {
    Canvas c;
    ui::radios(c, 1, app);
    return c.labels.find(text) != std::string::npos;
}

int main() {
    Radios app;
    Device device;
    assert(!app.update(0, true, -1, device));
    assert(!app.update(1, false, 0, device));
    assert(!device.starts && !device.reads && !device.stops);
    assert(shows(app, "Attach LoRa antenna") && shows(app, "Radios off"));

    const uint32_t first = UINT32_MAX - 100;
    assert(app.update(first, true, 0, device));
    assert(device.mode == RadioMode::LoRa && shows(app, "868 MHz"));
    assert(shows(app, "-128 dBm") && shows(app, "Stop"));
    device.dbm = -52;
    assert(!app.update(first + Radios::sampleMs - 1, true, -1, device));
    assert(device.reads == 1 && app.dbm() == -128);
    assert(app.update(first + Radios::sampleMs, true, -1, device));
    assert(device.reads == 2 && shows(app, "-52 dBm"));
    assert(app.update(first + Radios::limitMs, true, 1, device));
    assert(shows(app, "Timed out") && device.starts == 1 && !shows(app, "dBm"));

    assert(app.update(60000, true, 1, device));
    assert(device.mode == RadioMode::Ieee && shows(app, "Ch 15"));
    assert(shows(app, "Attach LoRa antenna"));
    assert(app.update(60001, true, 0, device));
    assert(device.mode == RadioMode::LoRa);
    device.failStop = true;
    assert(app.update(60002, true, 1, device));
    assert(app.stopping() && shows(app, "Stop failed") && !shows(app, "dBm"));
    assert(device.starts == 3 && device.mode == RadioMode::LoRa);
    device.failStop = false;
    assert(app.update(60003, false, 1, device));
    assert(!app.stopping() && device.mode == RadioMode::Off);

    for (int i = 0; i < 2; ++i) {
        device.failStart = true;
        assert(app.update(60100, true, i, device));
        assert(shows(app, "Start failed") && device.mode == RadioMode::Off);
        device.failStart = false;
        assert(app.update(60101, true, i, device));
        device.failRead = true;
        assert(app.update(60351, true, -1, device));
        assert(shows(app, "Read failed") && !shows(app, "dBm"));
        assert(device.mode == RadioMode::Off);
        device.failRead = false;
    }

    // Exercise explicit stops and hiding the tool (exit or blanking).
    for (int i = 0; i < 50; ++i) {
        assert(app.update(61000 + i, true, i % 2, device));
        assert(app.update(61000 + i, i % 4 < 2, i % 2, device));
        assert(app.mode() == RadioMode::Off && device.mode == RadioMode::Off);
    }
    assert(device.starts + 1 == device.stops); // One failed attempt.
}
