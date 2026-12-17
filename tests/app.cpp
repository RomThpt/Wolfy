#include <cassert>
#include <cstring>
#include "Application.h"

using namespace wolfy;

struct Fixture {
    Application app;
    bool displayReady = true;
    struct {
        int reads = 0;
        SystemReading reading;
        int utcMinutes() const { return reading.utcMinutes; }
        bool setUtcMinutes(int utc) { reading.utcMinutes = utc; return true; }
        SystemReading read() { ++reads; return reading; }
    } system;
    struct {
        int probes = 0, lines = 0, samples = 0;
        struct Pair { int d2, d3; };
        uint8_t probe(uint8_t) { ++probes; return 2; }
        std::optional<int> grove() { ++samples; return 1; }
        Pair hat() { ++samples; return {23, 45}; }
        bool read(uint8_t, uint8_t, uint8_t*, size_t) { return false; }
        bool send(const char*, int) { ++lines; return true; }
    } ports;
    struct Device {
        int starts = 0, stops = 0;
        bool stopOk = true;
        bool stop() { ++stops; return stopOk; }
    };
    struct Share : Device {
        bool disconnected = false;
        bool start(NearbyMode, int value, Nearby::Password&) {
            assert(value == 83);
            ++starts;
            return true;
        }
        bool publish(int) { return !disconnected; }
    } nearby;
    struct Receiver : Device {
        bool start(RadioMode) { ++starts; return true; }
        bool read(int& value) { value = -83; return true; }
    } radios;
    struct Installer : Device {
        Transfer result = Transfer::Waiting;
        int resets = 0;
        bool start(ThemeMode, ThemeInstall::Password&) { ++starts; return true; }
        Transfer poll(uint32_t) { return result; }
        bool reset() { ++resets; return true; }
    } themes;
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
    float gravity = 1;
    MotionReading readMotion() {
        assert(gyroStarts && app.navigation.screen() == Screen::Companion);
        return {sample, sample, speed, 0, 0, gravity};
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
        return app.update(now, input, *this, *this, *this, *this, displayReady);
    }
    void tap(uint32_t release, int x, int y, bool redraw = true) {
        poll(release - 5, {false, false, true, x, y});
        assert(poll(release) == redraw);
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
    assert(f.app.level.relative() && f.app.companion.life().xp() == 5);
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

void portLifecycle() {
    Fixture f;
    f.tap(10, 125, 10);
    f.tap(20, 50, 50);
    assert(f.app.navigation.screen() == Screen::Ports);
    f.poll(30, {false, false, true, 50, 50});
    f.poll(40, {false, false, true, 150, 50}); // Cancel by dragging off.
    f.poll(50);
    f.displayReady = false;
    f.tap(60, 50, 50, false);
    f.tap(70, 150, 110, false);
    assert(!f.ports.probes && !f.ports.samples && !f.ports.lines);
    f.displayReady = true;
    f.tap(80, 150, 110);
    f.tap(90, 50, 50);
    assert(f.ports.lines == 1 && f.ports.samples == 2 && f.ports.probes == 1);
    f.poll(30090); // Stop scan and export before the next sample.
    f.poll(30100, {false, false, true, 150, 110});
    f.poll(30105);
    f.poll(31200);
    assert(f.ports.lines == 1 && f.ports.probes == 1);
    f.tap(31210, 150, 110);
    f.tap(31220, 10, 10);
    f.poll(32220);
    assert(f.ports.lines == 2 && f.app.navigation.more());
    for (int i = 1; i < Navigation::pageCount; ++i) f.tap(32220 + 10 * i, 125, 10);
    assert(f.poll(32220 + 10 * (Navigation::pageCount - 1) + 250) && f.app.companion.frame() == 1);
    f.tap(32600, 125, 10);
    f.poll(62600);
    f.poll(62605, {false, false, true, 125, 10});
    f.poll(62610); // Wake consumes the page change.
    assert(f.app.navigation.more());
    for (int i = 1; i < Navigation::pageCount; ++i) f.tap(62610 + 10 * i, 125, 10);
    assert(f.poll(62610 + 10 * (Navigation::pageCount - 1) + 250) && f.app.companion.frame() == 1);
}

void radioLifecycle() {
    Fixture f;
    f.percent = 83;
    f.tap(10, 125, 10);
    f.tap(20, 150, 50);
    assert(f.app.navigation.screen() == Screen::Nearby && !f.nearby.starts);
    f.displayReady = false;
    f.tap(30, 190, 50, false);
    f.displayReady = true;
    f.poll(40, {false, true});
    f.poll(45, {true, true}); // Chord cancels activation.
    f.poll(50);
    assert(!f.nearby.starts);
    f.tap(60, 190, 50);
    assert(f.nearby.starts == 1);
    f.nearby.stopOk = false;
    f.tap(70, 10, 10);
    assert(f.nearby.stops == 1 && f.app.toolbox.stopping());
    f.tap(80, 50, 110);
    assert(f.app.navigation.screen() == Screen::Radios);
    f.tap(90, 190, 50, false);
    assert(!f.radios.starts);
    f.poll(100, {false, true});
    f.nearby.stopOk = true;
    f.poll(110);
    assert(!f.radios.starts && !f.app.toolbox.stopping());
    f.tap(120, 190, 110);
    assert(f.radios.starts == 1);
    f.radios.stopOk = false;
    f.poll(30120);
    f.poll(30121);
    assert(f.radios.stops == 2 && !f.app.navigation.awake());
    f.poll(30135, {false, false, true, 190, 110});
    f.poll(30140);
    f.tap(30150, 10, 10);
    f.tap(30160, 150, 50);
    f.tap(30170, 190, 110, false);
    assert(f.radios.starts == 1 && f.nearby.starts == 1);
    f.radios.stopOk = true;
    assert(f.poll(30175));
    f.tap(30190, 190, 110);
    assert(f.nearby.starts == 2);
    f.poll(60190, {false, true}); // Blank and wake in the same poll.
    f.poll(60200);
    assert(f.app.toolbox.nearby.mode() == NearbyMode::Off && f.nearby.starts == 2);
}

void staleActivation() {
    Fixture f;
    f.percent = 83;
    f.tap(10, 125, 10);
    f.tap(20, 150, 50);
    f.tap(30, 190, 110);
    const Input stop{false, false, true, 190, 110};
    f.poll(40, stop);
    f.nearby.disconnected = true;
    f.poll(50, stop);
    f.poll(60);
    assert(f.nearby.starts == 1 && f.nearby.stops == 1);

    f.nearby.disconnected = false;
    f.tap(70, 190, 110);
    f.nearby.stopOk = false;
    f.tap(80, 190, 110);
    const Input key2{false, true};
    f.poll(90, key2);
    f.nearby.stopOk = true;
    f.poll(100, key2);
    f.poll(110);
    assert(f.nearby.starts == 2 && !f.app.toolbox.stopping());

    f.tap(120, 10, 10);
    f.tap(130, 50, 110);
    f.tap(140, 190, 50);
    f.poll(20140);
    f.poll(40140);
    f.poll(60130, key2);
    f.poll(60140, key2); // Timeout while holding Stop.
    f.poll(60150);
    assert(f.radios.starts == 1 && f.radios.stops == 1);
    f.tap(60160, 190, 50);
    f.radios.stopOk = false;
    f.tap(60170, 190, 50);
    f.poll(60180, key2);
    f.poll(60880, key2);
    f.poll(60900);
    assert(f.app.navigation.more() && f.radios.starts == 2);
    f.tap(60910, 150, 50);
    f.tap(60920, 10, 10);
    assert(f.app.navigation.more() && f.app.toolbox.stopping());
}

void themeLifecycle() {
    Fixture f;
    auto& install = f.app.toolbox.themes;
    f.tap(10, 125, 10);
    f.tap(20, 150, 110);
    assert(f.app.navigation.screen() == Screen::Themes && !f.themes.starts);
    f.displayReady = false;
    f.tap(30, 190, 110, false);
    f.displayReady = true;
    f.poll(40, {false, false, true, 190, 50});
    f.poll(45, {false, false, true, 190, 80});
    f.poll(50);
    assert(!f.themes.starts && !f.themes.resets);

    f.tap(60, 190, 80);
    f.poll(30060);
    assert(f.app.navigation.awake() && install.mode() == ThemeMode::Wifi);
    assert(f.poll(120060) && !install.active());
    assert(!std::strcmp(install.message(), "Timed out"));
    f.poll(150059);
    assert(f.app.navigation.awake());
    f.poll(150060);
    assert(!f.app.navigation.awake());
    f.tap(150070, 190, 110, false); // Wake consumes Reset.
    assert(!f.themes.resets);

    f.tap(150080, 190, 50);
    assert(install.mode() == ThemeMode::Usb);
    const Input key2{false, true};
    f.poll(150090, key2);
    f.themes.result = Transfer::Installed;
    f.themes.stopOk = false;
    assert(f.poll(150100, key2) && install.stopping());
    f.themes.stopOk = true;
    assert(f.poll(150110, key2) && !install.stopping());
    f.poll(150120); // Releasing Stop must not restart USB.
    assert(!std::strcmp(install.message(), "Installed") && f.themes.starts == 2);
    f.tap(150130, 190, 110);
    assert(f.themes.resets == 1 && f.app.companion.life().xp() == 5);

    f.themes.result = Transfer::Waiting;
    f.tap(150140, 190, 80);
    f.displayReady = false;
    f.poll(150150);
    assert(!install.active() && f.themes.stops == 4);
}

void themeRadioExclusion() {
    Fixture f;
    f.percent = 83;
    f.tap(10, 125, 10);
    f.tap(20, 150, 110);
    f.tap(30, 190, 80);
    f.themes.stopOk = false;
    f.tap(40, 10, 10);
    assert(f.app.navigation.more() && f.app.toolbox.stopping());
    f.tap(50, 150, 50);
    f.tap(60, 190, 50, false);
    f.tap(70, 10, 10);
    f.tap(80, 50, 110);
    f.tap(90, 190, 110, false);
    assert(!f.nearby.starts && !f.radios.starts);
    f.poll(30090);
    const int retries = f.themes.stops;
    f.themes.stopOk = true;
    f.poll(30100);
    assert(!f.app.navigation.awake() && f.themes.stops == retries + 1);
    f.tap(30110, 190, 110, false);
    f.tap(30120, 190, 110);
    assert(f.radios.starts == 1);
    f.radios.stopOk = false;
    f.tap(30130, 10, 10);
    f.tap(30140, 150, 110);
    f.tap(30150, 190, 80, false);
    const Input usb{false, false, true, 190, 50};
    f.poll(30160, usb);
    f.radios.stopOk = true;
    f.poll(30170, usb);
    f.poll(30180);
    assert(f.themes.starts == 1 && !f.app.toolbox.stopping());
    f.tap(30190, 190, 80);
    assert(f.themes.starts == 2);
}

void controlsAndSystem() {
    Fixture f;
    f.poll(0);
    assert(!f.system.reads && !f.nearby.starts && !f.radios.starts && !f.themes.starts);
    auto shortcuts = [&](int t) {
        f.poll(t, {false, false, true, 110, 8});
        f.poll(t + 10, {false, false, true, 110, 100});
        assert(f.poll(t + 20) && f.app.navigation.screen() == Screen::Controls);
    };
    shortcuts(10);
    f.tap(40, 160, 50);
    assert(f.app.navigation.screen() == Screen::Radios && !f.radios.starts);
    f.tap(50, 180, 50);
    assert(!std::strcmp(f.app.toolbox.radioStatus(), "LoRa"));
    f.radios.stopOk = false;
    f.tap(60, 10, 10);
    shortcuts(70);
    f.tap(100, 160, 100);
    assert(f.app.navigation.nativeIndex() == 0 && f.system.reads == 1);
    assert(!std::strcmp(f.app.toolbox.radioStatus(), "Stopping"));
    f.radios.stopOk = true;
    assert(f.poll(110) && !std::strcmp(f.app.toolbox.radioStatus(), "Off"));
    f.poll(1099);
    assert(f.system.reads == 1);
    assert(f.poll(1100) && f.system.reads == 2);
    f.poll(30100);
    f.poll(31100);
    assert(f.system.reads == 2 && !f.app.navigation.awake());
    f.poll(31110, {false, true});
    f.poll(31120);
    assert(f.system.reads == 3 && f.app.navigation.nativeIndex() == 0);
    f.tap(31130, 10, 10);
    f.poll(33000);
    assert(f.system.reads == 3 && f.app.navigation.focus() == Navigation::firstNative);
}

void progression() {
    Fixture f;
    f.tap(10, 50, 80);
    f.sample = Sample::Fresh;
    f.poll(50);
    f.gravity = -1;
    f.poll(90);
    f.poll(130);
    assert(f.app.companion.pose() == Pose::Flip);
    f.gravity = 1;
    f.poll(2000);
    f.gravity = 2;
    f.poll(2040);
    f.gravity = 1;
    f.poll(2080);
    f.gravity = 2;
    f.poll(2120);
    assert(f.app.companion.pose() == Pose::Shake && f.app.companion.life().xp() == 2);
    f.tap(2130, 10, 10);
    f.tap(2140, 125, 10);
    f.tap(2150, 150, 110);
    f.tap(2160, 190, 80);
    f.themes.result = Transfer::Committed;
    f.poll(2170);
    f.poll(2180);
    f.themes.result = Transfer::Installed;
    f.poll(2190);
    assert(f.app.companion.life().xp() == 7);
}

void sleepBlocked() {
    Fixture f;
    f.tap(10, 125, 10);
    f.tap(20, 50, 110);
    f.tap(30, 190, 50);
    f.radios.stopOk = false;
    f.tap(40, 10, 10);
    f.poll(50, {true});
    f.poll(750);
    f.tap(760, 140, 10);
    f.tap(770, 150, 110);
    f.tap(780, 150, 110);
    assert(!f.app.sleepRequested && !std::strcmp(f.app.navigation.message, "Busy - retry"));
    f.radios.stopOk = true;
    f.tap(790, 150, 110);
    f.poll(800, {false, false, true, 150, 110});
    f.displayReady = false;
    f.poll(810);
    assert(!f.app.sleepRequested && f.app.navigation.screen() == Screen::Setup);
    assert(!f.app.navigation.settings().dim);
}

void configuration() {
    Fixture f;
    auto& nav = f.app.navigation;
    f.poll(0, {true});
    f.poll(700);
    f.tap(710, 140, 10);
    assert(nav.screen() == Screen::Setup);
    f.tap(720, 20, 45);
    assert(f.app.companion.sound() && nav.settings().volume == 1);
    f.tap(730, 20, 75);
    assert(nav.settings().saver);
    f.tap(740, 150, 75);
    assert(nav.screen() == Screen::Clock && nav.utc == 0);
    f.tap(750, 30, 45);
    f.tap(760, 150, 45);
    f.tap(770, 30, 110);
    assert(f.system.utcMinutes() == -1);
    f.system.reading.utcMinutes = 1439;
    f.tap(780, 150, 75);
    f.tap(790, 30, 45);
    f.tap(800, 150, 45);
    f.tap(810, 150, 110);
    assert(f.system.utcMinutes() == 0);
    f.tap(820, 10, 10);
    f.tap(830, 150, 110);
    assert(nav.screen() == Screen::Sleep && !f.app.sleepRequested);
    f.poll(15829);
    assert(nav.awake());
    f.poll(15830);
    assert(!nav.awake() && nav.screen() == Screen::Setup);
    f.tap(15840, 150, 110, false);
    assert(nav.screen() == Screen::Setup && !f.app.sleepRequested);
    f.tap(15850, 150, 110);
    f.tap(15860, 150, 110);
    assert(f.app.sleepRequested);
    f.poll(15865);
    assert(!f.app.sleepRequested);
    f.app.companion.event(15866, LifeEvent::Tool);
    f.tap(15880, 150, 110);
    f.tap(15890, 150, 110);
    assert(!f.app.sleepRequested && !std::strcmp(nav.message, "Save pending"));
    f.tap(15900, 10, 10);
    f.tap(15910, 10, 10);
    assert(nav.launcherUtc == 0 && !f.nearby.starts && !f.themes.starts && !f.radios.starts);
}

int main() {
    sleepBlocked();
    configuration();
    progression();
    controlsAndSystem();
    themeLifecycle();
    themeRadioExclusion();
    staleActivation();
    portLifecycle();
    radioLifecycle();
    companion();
    motionLoss();
    chargeReactions();
    level();
    powerAndRemote();
}
