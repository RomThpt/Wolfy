#include <cassert>
#include <cstring>
#include "Application.h"

using namespace wolfy;

struct Fixture {
    Application app;
    int reads = 0;
    int starts = 0;
    int stops = 0;
    int gyroStarts = 0;
    bool stopOk = true;
    float speed = 0;
    bool available = true;
    Sample sample = Sample::Pending;

    int percent = -1;
    bool charging = false;

    bool read(uint8_t address, uint8_t reg, uint8_t* bytes, size_t count) {
        ++reads;
        if (percent < 0) return false;
        if (address == 0x49) {
            assert(count == 1);
            bytes[0] = charging ? 0x10 : 0;
        } else {
            assert(count == 2);
            bytes[0] = reg == 0x10 ? percent : 100;
            bytes[1] = 0;
        }
        return true;
    }
    bool start() { ++starts; return available; }
    bool stop() { ++stops; return stopOk; }
    bool startGyro() { ++gyroStarts; return available; }
    Sample readGyro(float& z) {
        assert(gyroStarts && app.navigation.screen() == Screen::Companion);
        z = speed;
        return sample;
    }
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
    f.tap(10, 150, 80);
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
    f.tap(780, 150, 80);
    assert(f.starts == 2 && f.app.level.status() == LevelStatus::Unavailable);
    f.tap(800, 10, 10);
    assert(f.app.navigation.screen() == Screen::Launcher);
}

void powerAndRemote() {
    Fixture f;
    assert(f.poll(0));
    const int first = f.reads;
    assert(first > 0 && !f.poll(10));
    f.tap(20, 200, 110);
    assert(f.reads == 2 * first);
    assert(!f.poll(1019));
    assert(f.poll(1020));
    assert(f.reads == 3 * first);

    f.tap(1040, 10, 10);
    f.tap(1060, 150, 50);
    assert(!f.app.remote.configured());
    f.tap(1080, 30, 50);
    assert(!f.poll(31080));
    assert(!f.app.navigation.awake() && f.reads == 3 * first);
    assert(f.poll(31090, {false, false, true, 30, 50}));
    assert(f.app.navigation.awake() && f.reads == 4 * first);
    assert(!f.poll(31100));
    assert(f.starts == 0);
}

void companion() {
    Fixture f;
    auto& wolf = f.app.companion;
    assert(f.poll(0) && !wolf.sound() && wolf.pose() == Pose::Idle);
    assert(!f.poll(200));
    assert(f.poll(250) && wolf.frame() == 1);
    assert(f.poll(12000) && wolf.pose() == Pose::Doze);
    assert(f.poll(30000, {true}) && wolf.pose() == Pose::Wake);
    f.poll(30010);
    assert(f.app.navigation.focus() == 0);
    f.tap(30100, 50, 80);
    assert(f.gyroStarts == 1 && !wolf.light());
    f.tap(30200, 155, 50);
    assert(wolf.pose() == Pose::Happy && wolf.light() && !wolf.beep());
    f.tap(30300, 155, 115);
    assert(wolf.sound() && !wolf.beep());
    f.tap(30600, 155, 80);
    assert(wolf.pose() == Pose::Howl && wolf.beep());
    f.tap(30620, 10, 10);
    assert(wolf.sound() && !wolf.light() && !wolf.beep() && f.stops == 1);
    f.tap(30640, 50, 80);
    f.stopOk = false;
    assert(!f.poll(60640) && f.stops == 2);
    f.stopOk = true;
    assert(!f.poll(60650) && f.stops == 3);
    assert(f.poll(60700, {false, false, true, 155, 115}));
    f.poll(60705); // Wake consumes the sound toggle.
    assert(wolf.pose() == Pose::Wake && wolf.sound() && f.gyroStarts == 3);
}

void chargeReactions() {
    Fixture f;
    f.percent = 15;
    assert(f.poll(0) && f.app.companion.pose() == Pose::Tired);
    f.charging = true;
    assert(f.poll(1000) && f.app.companion.pose() == Pose::Charging);
    f.percent = -1;
    assert(f.poll(2000) && f.app.companion.pose() == Pose::Idle);
}

void motionLoss() {
    Fixture f;
    f.tap(10, 50, 80);
    auto& wolf = f.app.companion;
    f.sample = Sample::Fresh;
    assert(!f.app.gyroReady());
    assert(f.poll(30) && f.app.gyroReady());
    f.sample = Sample::Pending;
    assert(f.poll(90) && !f.app.gyroReady());
    f.sample = Sample::Fresh;
    f.speed = 200;
    f.poll(100); // Missing samples invalidate the quiet reading.
    assert(wolf.pose() == Pose::Idle);
    f.speed = 0;
    f.poll(120);
    f.sample = Sample::Error;
    assert(f.poll(125) && !f.app.gyroReady());
    f.sample = Sample::Fresh;
    f.speed = -200;
    assert(f.poll(140) && f.app.gyroReady());
    assert(wolf.pose() == Pose::Idle);
    f.speed = 0;
    f.poll(160);
    f.speed = 200;
    assert(f.poll(180) && wolf.pose() == Pose::Run);
    f.tap(200, 10, 10);
    f.available = false;
    f.tap(220, 50, 80);
    assert(!f.app.gyroReady());
    f.tap(240, 150, 80);
    assert(wolf.pose() == Pose::Howl);
}

int main() {
    companion();
    motionLoss();
    chargeReactions();
    level();
    powerAndRemote();
}
