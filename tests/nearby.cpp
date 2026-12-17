#include "NearbyView.h"

#include <cassert>
#include <string>

using namespace wolfy;

struct Radio {
    bool pending = false;
    bool takeFind() {
        const bool find = pending;
        pending = false;
        return find;
    }
    bool running = false, failStart = false, failStop = false, disconnected = false;
    int starts = 0, stops = 0, value = -1;

    bool start(NearbyMode mode, uint8_t level, Nearby::Password& password) {
        assert(!running && !*password && mode != NearbyMode::Off);
        running = true; // Even a partial start needs cleanup.
        ++starts;
        if (mode == NearbyMode::Wifi) std::strcpy(password, "ABCDEFGHIJKL");
        value = level;
        return !failStart;
    }

    bool startBeacon(Nearby::BeaconName& name) {
        assert(!running && !*name);
        ++starts;
        running = true;
        std::strcpy(name, "Wolfy-AD52F1");
        return !failStart;
    }

    bool advertising() const { return running && !disconnected; }

    bool publish(uint8_t level) {
        assert(running);
        value = level;
        return !disconnected;
    }

    bool stop() {
        assert(running);
        ++stops;
        running = failStop;
        return !running;
    }
};

struct Canvas {
    float size = 1;
    std::string labels;
    void setTextSize(float scale) { size = scale; }
    void setTextColor(uint16_t) {}
    void fillRoundRect(int, int, int, int, int, uint16_t) {}
    void drawString(const char* label, int x, int y) {
        assert(y >= 32 && y + 8 * size <= 135);
        assert(x >= 0 && x + std::strlen(label) * 6 * size <= (x < 170 ? 166 : 240));
        labels += label;
    }

    bool has(const char* text) const { return labels.find(text) != std::string::npos; }
};

static Canvas draw(const Nearby& app) {
    Canvas c;
    ui::nearby(c, 0, app);
    return c;
}

static void beacon() {
    Radio radio;
    Nearby app;
    const uint32_t first = UINT32_MAX - 100;
    assert(!app.update(first - 1, false, 2, {}, radio) && !radio.starts);
    assert(app.update(first, true, 2, {}, radio));
    assert(app.mode() == NearbyMode::Beacon && draw(app).has("Beacon on"));
    assert(draw(app).has("Wolfy-AD52F1") && !*app.password() && radio.value == -1);
    assert(!app.update(first + 1, true, -1, {"79%"}, radio) && radio.value == -1);
    assert(app.update(first + Nearby::limitMs, true, 2, {}, radio));
    assert(!*app.beaconName() && !radio.running && draw(app).has("Timed out"));
    radio.failStart = true;
    assert(app.update(120001, true, 2, {}, radio));
    assert(!*app.beaconName() && !radio.running && draw(app).has("Start failed"));
    radio.failStart = false;
    assert(app.update(120002, true, 2, {}, radio));
    radio.disconnected = true;
    assert(app.update(120003, true, -1, {}, radio));
    assert(!*app.beaconName() && !radio.running && draw(app).has("Beacon ended"));
    radio.disconnected = false;
    assert(app.update(120004, true, 2, {}, radio));
    assert(app.update(120005, true, 1, {"84%"}, radio));
    assert(!*app.beaconName() && radio.value == 84 && app.mode() == NearbyMode::Ble);
    assert(app.update(120006, true, 2, {"84%"}, radio));
    radio.failStop = true;
    const int starts = radio.starts;
    assert(app.update(120007, true, 0, {"84%"}, radio));
    assert(app.stopping() && !*app.beaconName() && radio.starts == starts);
    assert(app.update(120008, false, -1, {}, radio));
    radio.failStop = false;
    assert(app.update(120009, true, 2, {}, radio));
    assert(!radio.running && !app.stopping() && radio.starts == starts);
}

static void linkSession() {
    Radio radio;
    Nearby app;
    const uint32_t start = UINT32_MAX - 100;
    assert(app.update(start, true, 0, {"42%"}, radio));
    radio.pending = true;
    assert(app.update(start + 1, true, -1, {"42%"}, radio));
    assert(draw(app).has("Here I am!") && !radio.pending);
    assert(app.toneHz(start + 100) == 1800 && !app.toneHz(start + 101));
    assert(!app.update(start + 1200, true, -1, {"42%"}, radio));
    assert(app.update(start + 1201, true, -1, {"42%"}, radio));
    assert(!app.finding() && draw(app).has("Wi-Fi: Wolfy"));
    radio.pending = true;
    assert(app.update(start + Nearby::limitMs - 1, true, -1, {"41%"}, radio));
    assert(app.finding() && radio.value == 41);
    radio.failStop = true;
    assert(app.update(start + Nearby::limitMs, true, -1, {"41%"}, radio));
    assert(!app.finding() && !app.toneHz(start + Nearby::limitMs) && app.stopping());
}

int main() {
    linkSession();
    beacon();
    Nearby app;
    Radio radio;
    BatteryDisplay full{"100%"}, empty{"0%"}, half{"50%"};
    assert(!app.update(0, true, -1, full, radio));
    assert(!app.update(1, false, 0, full, radio));
    assert(!radio.starts && draw(app).has("Sharing off"));

    for (auto bad : {BatteryDisplay{}, BatteryDisplay{"101%"}, BatteryDisplay{"3x%"}}) {
        assert(app.update(2, true, 1, bad, radio));
        assert(draw(app).has("No reading") && !radio.starts);
    }

    assert(app.update(3, true, 0, empty, radio));
    assert(radio.running && radio.value == 0 && draw(app).has("ABCDEFGHIJKL"));
    assert(!app.update(4, true, -1, half, radio));
    assert(radio.value == 50);
    assert(app.update(5, true, 1, full, radio));
    assert(radio.stops == 1 && radio.value == 100);
    assert(draw(app).has("BLE on") && !*app.password());
    assert(!app.update(6, true, -1, empty, radio) && radio.value == 0);
    assert(app.update(7, true, -1, {}, radio));
    assert(!radio.running && draw(app).has("No reading"));

    radio.failStart = true;
    assert(app.update(8, true, 0, full, radio));
    assert(!radio.running && !*app.password() && draw(app).has("Start failed"));
    radio.failStart = false;
    assert(app.update(9, true, 0, full, radio));
    radio.failStop = true;
    const int starts = radio.starts;
    assert(app.update(10, true, 1, full, radio));
    assert(draw(app).has("Stop failed") && !*app.password());
    radio.failStop = false;
    assert(app.update(11, false, -1, full, radio));
    assert(!radio.running && radio.starts == starts && !app.stopping());

    assert(app.update(12, true, 1, full, radio));
    radio.disconnected = true;
    assert(app.update(13, true, -1, full, radio));
    assert(!radio.running && draw(app).has("Share ended"));
    radio.disconnected = false;

    const uint32_t first = UINT32_MAX - 100;
    assert(app.update(first, true, 0, full, radio));
    assert(!app.update(first + Nearby::limitMs - 1, true, -1, half, radio));
    assert(app.update(first + Nearby::limitMs, true, 1, half, radio));
    assert(!radio.running && draw(app).has("Timed out"));

    for (int i = 0; i < 50; ++i) {
        assert(app.update(120000 + i, true, i % 2, full, radio));
        assert(app.update(120000 + i, i % 4 < 2, i % 2, full, radio));
        assert(!radio.running && !*app.password() && app.mode() == NearbyMode::Off);
    }
    assert(radio.starts + 1 == radio.stops); // One stop required a retry.
}
