#include <cassert>
#include <cstring>
#include "Application.h"

using namespace wolfy;

struct Fixture {
    Application app;
    int reads = 0;
    int starts = 0;
    int stops = 0;
    bool available = true;
    Sample sample = Sample::Pending;

    bool read(uint8_t, uint8_t, uint8_t*, size_t) {
        ++reads;
        return false; // No gauge or charger.
    }
    bool start() { ++starts; return available; }
    void stop() { ++stops; }
    Sample read(float& x, float& y, float& z) {
        assert(available && starts > stops);
        x = y = 0;
        z = 1;
        return sample;
    }
    bool send(const char*, uint32_t, uint32_t) {
        assert(false && "Unconfigured remote must not send");
        return false;
    }

    bool poll(uint32_t now, Input input = {}) {
        return app.update(now, input, *this, *this, *this);
    }
    void tap(uint32_t release, int x, int y) {
        poll(release - 5, {false, false, true, x, y});
        assert(poll(release));
    }
};

void level() {
    Fixture f;
    f.tap(10, 100, 50);
    assert(f.starts == 1 && f.app.navigation.screen() == Screen::Level);
    assert(std::strcmp(f.app.battery.display().percent, "-") == 0);

    for (uint32_t t = 40; t <= 320; t += 40) {
        f.sample = Sample::Fresh;
        assert(f.poll(t));
        f.sample = Sample::Pending;
        assert(!f.poll(t + 5));
        if (t < 320) assert(!f.app.level.zero());
    }
    assert(f.app.level.status() == LevelStatus::Stable);
    f.tap(420, 190, 60); // Last conversion is now stale.
    assert(f.app.level.status() == LevelStatus::Unavailable);
    assert(!f.app.level.relative());

    f.sample = Sample::Fresh;
    for (uint32_t t = 460; t <= 740; t += 40) f.poll(t);
    f.sample = Sample::Pending;
    f.tap(750, 190, 60);
    assert(f.app.level.relative());
    f.sample = Sample::Error;
    assert(f.poll(755));
    assert(f.app.level.status() == LevelStatus::Unavailable);
    f.tap(765, 10, 10);
    assert(!f.app.level.relative() && f.stops == 1);

    f.available = false;
    f.tap(780, 100, 50);
    assert(f.starts == 2 && f.app.level.status() == LevelStatus::Unavailable);
    f.tap(800, 10, 10);
    assert(f.app.navigation.screen() == Screen::Launcher);
}

void powerAndRemote() {
    Fixture f;
    assert(f.poll(0));
    const int first = f.reads;
    assert(first > 0 && !f.poll(10));
    f.tap(20, 200, 60);
    assert(f.reads == 2 * first);
    assert(!f.poll(1019));
    assert(f.poll(1020));
    assert(f.reads == 3 * first);

    f.tap(1040, 10, 10);
    f.tap(1060, 30, 50);
    assert(!f.app.remote.configured());
    f.tap(1080, 30, 50);
    assert(!f.poll(31080));
    assert(!f.app.navigation.awake() && f.reads == 3 * first);
    assert(f.poll(31090, {false, false, true, 30, 50}));
    assert(f.app.navigation.awake() && f.reads == 4 * first);
    assert(!f.poll(31100));
    assert(f.starts == 0);
}

int main() {
    level();
    powerAndRemote();
}
