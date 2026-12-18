#include <cassert>
#include <cstring>
#include "Application.h"
#include "Routes.h"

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
        bool startBeacon(Nearby::BeaconName& name) {
            ++starts;
            std::strcpy(name, "Wolfy-BBF012");
            return true;
        }
        bool advertising() const { return !disconnected; }
        bool start(NearbyMode, int value, Nearby::Password&) {
            assert(value == 83);
            ++starts;
            return true;
        }
        bool publish(int) { return !disconnected; }
        bool takeFind() { return false; }
    } nearby;
    struct Receiver : Device {
        const char* loraError() const { return ""; }
        int channel = 0;
        bool setChannel(int next) { channel = next; return true; }
        bool start(RadioMode) { ++starts; return true; }
        bool read(int& value) { value = -83; return true; }
    } radios;
    struct Installer : Device {
        Transfer result = Transfer::Waiting;
        int resets = 0;
        bool start(ThemeMode, ThemeInstall::Password&) { ++starts; return true; }
        Transfer poll(uint32_t) { return result; }
        bool reset() { ++resets; return true; }
        const char* slotName(int slot) const { return slot == 1 ? "Night" : nullptr; }
        bool selectSlot(int slot) { return slot == 1; }
    } themes;
    struct Config {
        Navigation& nav;
        Settings candidate{};
        ConfigState result = ConfigState::Waiting;
        int starts = 0, cancels = 0;
        bool start() { ++starts; return true; }
        void cancel() { ++cancels; }
        ConfigState poll() const { return result; }
        bool apply() { return nav.applySettings(candidate); }
    } config{app.navigation};
    struct Hid : Device {
        HidLink state = HidLink::Waiting;
        int reports = 0, dx = 0, dy = 0;
        bool start(bool) { ++starts; return true; }
        HidLink link() { return state; }
        int passkey() const { return -1; }
        uint16_t peer() const { return 0x1234; }
        bool mouse(int8_t x, int8_t y, uint8_t) {
            dx = x;
            dy = y;
            ++reports;
            return true;
        }
        bool media(uint8_t) { ++reports; return true; }
    } hid;
    struct Home {
        int starts = 0, cancels = 0;
        HomeResult result = HomeResult::Waiting;
        bool start(int, const HomeReading&) { ++starts; return true; }
        HomeResult poll(HomeReading& reading) {
            if (result == HomeResult::Received) reading = {'H', '0', "21 C", "345678ab"};
            return result;
        }
        void cancel() { ++cancels; }
    } home;
    struct Updates {
        int starts = 0, cancels = 0, installs = 0;
        firmware::State result = firmware::State::Receiving;
        bool start() { ++starts; return true; }
        void cancel() { ++cancels; }
        firmware::State poll(uint32_t) const { return result; }
        firmware::State install() { ++installs; return firmware::State::Installed; }
        int percent() const { return 0; }
        uint32_t release() const { return 2; }
    } updates;
    struct Wan : Device {
        WanResult result = WanResult::Pending;
        bool enabled() const { return true; }
        bool join() { ++starts; return true; }
        bool ready() const { return true; }
        WanResult poll() const { return result; }
        bool send(WanPayload) { assert(false); return false; }
    } wan;
    struct Fsk : Device {
        bool transmitEnabled() const { return false; }
        bool start() { ++starts; return true; }
        FskRead read(FskPacket&) { return FskRead::Idle; }
        bool send(const FskPacket&, bool) { assert(false); return false; }
    } fsk;
    struct Chat : Device {
        bool transmitEnabled() const { return false; }
        bool demo = false;
        const char* start(bool local) { ++starts; demo = local; return nullptr; }
        ChatRead receive(ChatText&) { assert(!demo); return ChatRead::Idle; }
        bool local(bool, const char* text, ChatText& recipient) {
            assert(demo);
            std::strcpy(recipient, text);
            return true;
        }
        bool send(const char*, bool) { assert(false); return false; }
    } chat;
    struct Mesh : Device {
        int reads = 0;
        MeshRole arm() const { return MeshRole::Relay; }
        bool start() { ++starts; return true; }
        MeshResult receive(ChatText&) { ++reads; return MeshResult::Idle; }
        bool demo(const char* text, ChatText& recipient) {
            std::strcpy(recipient, text);
            return true;
        }
        bool send(const char*) { assert(false); return false; }
    } mesh;
    struct RadioSetup {
        RadioConfig config;
        RadioConsent consent;
        struct State { RadioConfig config; uint32_t used; bool antenna, tx, available; };
        State state() const { return {config, 0, consent.antenna(), consent.armed(), true}; }
        void configure(RadioConfig value) { config = value; consent = {}; }
        void confirmAntenna() { consent.confirm(config.france); }
        void toggleTransmit() { consent.arm(); }
    } radioSetup;
    struct Pair {
        PairState state = PairState::Receiving;
        int starts = 0, cancels = 0, installs = 0, removals = 0;
        bool start() { ++starts; return true; }
        PairState poll() const { return state; }
        PairRole role() const { return PairRole::MeshA; }
        bool confirm() { state = PairState::Confirmed; return true; }
        bool install() { ++installs; return true; }
        bool remove() { ++removals; return true; }
        void cancel() { ++cancels; state = PairState::Receiving; }
    } pair;
    struct Meshtastic : Device {
        bool eligible = false, tx = false;
        bool canListen() const { return eligible; }
        bool canSend() const { return tx; }
        bool start() { ++starts; return true; }
        MeshtasticEvent poll(MeshtasticText&) { return MeshtasticEvent::Idle; }
        MeshtasticSend send(const char*) { assert(false); return MeshtasticSend::Error; }
    } meshtastic;
    WalkieDevice walkie;
    DailyMotionSample dailyMotion;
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
    bool motionOn = false;
    bool start() { ++starts; motionOn = available; return motionOn; }
    bool stop() { ++stops; if (stopOk) motionOn = false; return stopOk; }
    bool startGyro() { ++gyroStarts; motionOn = available; return motionOn; }
    float gravity = 1;
    MotionReading readMotion() {
        assert(motionOn && gyroStarts && (app.navigation.screen() == Screen::Companion ||
                              app.toolbox.native.get<AirMouseApp>().pointing()));
        return {sample, sample, speed, 0, 0, gravity, 10, -20};
    }
    Sample read(float& x, float& y, float& z) {
        assert(available && motionOn);
        x = y = 0;
        z = gravity;
        return sample;
    }
    bool send(IrFrame) {
        assert(false && "Unconfigured remote must not send");
        return false;
    }

    void openTool(int id, uint32_t now, bool demo = false) {
        routes::open(app.navigation, id, [&](Input input) { poll(now, input); }, false, demo);
    }

    template<class App>
    App& open(uint32_t release = 60, bool demo = false) {
        openTool(menu::id<App>, release, demo);
        return app.toolbox.native.get<App>();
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
    f.openTool(1, 10);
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
    f.openTool(1, 780);
    assert(f.starts == 2 && f.app.level.status() == LevelStatus::Unavailable);
    f.tap(800, 10, 10);
    assert(f.app.navigation.screen() == Screen::Category);
}

void levelDisplayLoss() {
    Fixture f;
    f.openTool(1, 10);
    f.sample = Sample::Fresh;
    for (uint32_t t = 40; t <= 320; t += 40) f.poll(t);
    assert(f.app.level.status() == LevelStatus::Stable);
    f.displayReady = false;
    f.poll(330);
    assert(!f.motionOn && f.app.level.status() == LevelStatus::Unavailable);
    f.available = false;
    f.displayReady = true;
    assert(f.poll(340) && f.starts == 2 && !f.motionOn);
    f.tap(350, 190, 60);
    assert(!f.app.level.relative() && !f.app.companion.life().xp());
}

void remoteDisplayLoss() {
    Fixture f;
    f.app.remote = Remote{NecTv{"Test TV", 0, 0, 1, 2, 3, true}};
    f.openTool(0, 10);
    assert(f.app.remote.configured());
    constexpr Input down{false, true};
    f.poll(20, down);
    f.displayReady = false;
    f.poll(30, down);
    f.displayReady = true;
    f.poll(40); // Release after recovery must not reach the sender.
    assert(!*f.app.remote.status());
    f.tap(50, 100, 10);
    assert(f.app.remote.climate() && !f.app.remote.configured());
    f.tap(60, 30, 50);
    f.tap(70, 10, 10);
    assert(!f.app.remote.climate() && f.app.navigation.screen() == Screen::Category);
}

void powerAndRemote() {
    Fixture f;
    assert(f.poll(0));
    const int first = f.reads;
    assert(first > 0 && !f.poll(10));
    f.tap(20, 200, 10);
    assert(f.reads == 2 * first);
    assert(!f.poll(1019));
    assert(f.poll(1020));
    assert(f.reads == 3 * first);

    f.tap(1040, 10, 10);
    f.openTool(0, 1060);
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
    f.tap(30100, 140, 50);
    assert(f.gyroStarts == 1 && !wolf.light());
    f.tap(30200, 155, 50);
    assert(wolf.pose() == Pose::Happy && wolf.light() && !wolf.beep());
    f.tap(30300, 155, 115);
    assert(wolf.sound() && !wolf.beep());
    f.tap(30600, 155, 80);
    assert(wolf.pose() == Pose::Howl && wolf.beep());
    f.tap(30620, 10, 10);
    assert(wolf.sound() && !wolf.light() && !wolf.beep() && f.stops == 1);
    f.tap(30640, 140, 50);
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

void companionDisplayLoss() {
    Fixture f;
    f.tap(10, 140, 50);
    f.sample = Sample::Fresh;
    f.poll(30); // Arm twist and face-up detection.
    f.displayReady = false;
    f.poll(35);
    f.displayReady = true;
    f.speed = 200;
    f.gravity = -1;
    f.poll(50);
    f.poll(70);
    assert(f.app.companion.pose() == Pose::Idle && !f.app.companion.life().xp());
}

void motionLoss() {
    Fixture f;
    f.tap(10, 140, 50);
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
    f.tap(220, 140, 50);
    assert(!f.app.gyroReady());
    f.tap(240, 150, 80);
    assert(wolf.pose() == Pose::Howl);
}

void portLifecycle() {
    Fixture f;
    f.openTool(4, 20);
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
    assert(f.ports.lines == 2 && f.app.navigation.screen() == Screen::Category);
    f.tap(32230, 10, 10);
    f.tap(32240, 10, 10);
    assert(f.poll(32490) && f.app.companion.frame() == 1);
    f.tap(32600, 50, 110);
    f.poll(62600);
    f.poll(62605, {false, false, true, 10, 10});
    f.poll(62610); // Wake consumes Back.
    assert(f.app.navigation.screen() == Screen::Menu);
    f.tap(62620, 10, 10);
    assert(f.poll(62870) && f.app.companion.frame() == 1);
}

void beaconLifecycle() {
    Fixture f;
    auto& box = f.app.toolbox;
    f.openTool(5, 20);
    f.poll(30, {false, false, true, 190, 80});
    f.poll(40, {false, false, true, 190, 110});
    f.poll(50);
    assert(!f.nearby.starts);
    f.tap(60, 190, 80);
    assert(box.nearby.mode() == NearbyMode::Beacon && !std::strcmp(box.radioStatus(), "BLE"));
    f.poll(30060);
    assert(!f.app.navigation.awake() && !*box.nearby.beaconName() && f.nearby.stops == 1);
    f.poll(30070, {false, false, true, 190, 80});
    f.poll(30080);
    assert(f.nearby.starts == 1 && box.nearby.mode() == NearbyMode::Off);
    f.poll(30090, {false, true});
    f.poll(30100);
    assert(f.nearby.starts == 2 && box.nearby.mode() == NearbyMode::Beacon);
    f.tap(30110, 10, 10);
    assert(f.nearby.stops == 2 && !*box.nearby.beaconName());
}

void radioLifecycle(bool lora) {
    Fixture f;
    f.percent = 83;
    f.openTool(5, 20);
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
    f.openTool(6, 80);
    assert(f.app.navigation.screen() == Screen::Radios);
    f.tap(90, 190, 50, false);
    assert(!f.radios.starts);
    f.poll(100, {false, true});
    f.nearby.stopOk = true;
    f.poll(110);
    assert(!f.radios.starts && !f.app.toolbox.stopping());
    f.tap(120, 190, lora ? 50 : 110);
    assert(f.radios.starts == 1 && bool(f.app.toolbox.radios.toneHz(120)) == lora);
    f.radios.stopOk = false;
    f.poll(30120);
    f.poll(30121);
    assert(f.radios.stops == 2 && !f.app.navigation.awake());
    assert(!f.app.toolbox.radios.toneHz(30121) && !f.app.toolbox.radios.pulse().count());
    f.poll(30135, {false, false, true, 190, 110});
    f.poll(30140);
    f.tap(30150, 10, 10);
    f.openTool(5, 30160);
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

void radioPulseControls() {
    Fixture f;
    auto& radio = f.app.toolbox.radios;
    f.openTool(6, 20);
    f.tap(30, 190, 80);
    f.tap(40, 50, 80);
    assert(radio.threshold() == -75 && !f.radios.starts);
    f.tap(50, 190, 50);
    f.tap(60, 50, 80);
    assert(radio.showPeaks() && f.radios.starts == 1);
    f.poll(20000, {true});
    f.poll(20001);
    f.poll(40000, {true});
    f.poll(40001);
    const Input limit{false, false, true, 190, 80};
    f.poll(60040, limit);
    f.poll(60050, limit);
    f.poll(60060);
    assert(radio.mode() == RadioMode::Off && radio.threshold() == -75);
    assert(!radio.showPeaks() && !radio.summary() && radio.historyCount() == 1);
    f.tap(60070, 50, 80);
    assert(radio.summary() && radio.summary()->mean() == -83 && f.radios.starts == 1);
}

void channelControls() {
    Fixture f;
    auto& radio = f.app.toolbox.radios;
    f.openTool(6, 20);
    f.tap(30, 190, 110);
    assert(f.radios.channel == 15 && radio.channelStats(15).count == 1);
    f.poll(40, {true});
    f.poll(50);
    f.poll(60, {false, true});
    f.poll(70);
    assert(f.radios.channel == 16 && !radio.fresh());
    f.poll(280);
    assert(radio.channelStats(16).count == 1 && f.radios.starts == 1);
    f.poll(30280, {false, false, true, 190, 80});
    f.poll(30290);
    assert(radio.mode() == RadioMode::Off && radio.threshold() == -80);
    assert(!radio.channelStats(16).count && f.radios.starts == 1);
}

void staleActivation() {
    Fixture f;
    f.percent = 83;
    f.openTool(5, 20);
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
    f.openTool(6, 130);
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
    assert(f.app.navigation.screen() == Screen::Launcher && f.radios.starts == 2);
    f.openTool(5, 60910);
    f.tap(60920, 10, 10);
    assert(f.app.navigation.screen() == Screen::Category && f.app.toolbox.stopping());
}

void themeLifecycle() {
    Fixture f;
    auto& install = f.app.toolbox.themes;
    f.openTool(7, 20);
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
    f.openTool(7, 20);
    f.tap(30, 190, 80);
    f.themes.stopOk = false;
    f.tap(40, 10, 10);
    assert(f.app.navigation.screen() == Screen::Category && f.app.toolbox.stopping());
    f.openTool(5, 50);
    f.tap(60, 190, 50, false);
    f.tap(70, 10, 10);
    f.openTool(6, 80);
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
    f.openTool(7, 30140);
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
    assert(f.system.reads == 3 && f.app.navigation.screen() == Screen::Controls && f.app.navigation.focus() == 3);
}

void progression() {
    Fixture f;
    f.tap(10, 140, 50);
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
    f.openTool(7, 2150);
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
    f.openTool(6, 20);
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

void offlineEntry() {
    Fixture f;
    for (int id = 0; id < Navigation::toolCount; ++id) {
        const int time = 10 + 800 * id;
        f.openTool(id, time);
        f.poll(time + 20, {false, true});
        f.poll(time + 720);
        assert(f.app.navigation.screen() == Screen::Launcher);
    }
    assert(!f.app.navigation.focus());
    assert(!f.nearby.starts && !f.radios.starts && !f.themes.starts && !f.hid.starts);
    assert(!f.config.starts && !f.updates.starts && !f.ports.lines && !f.ports.probes);
    assert(!f.app.companion.life().xp() && !f.motionOn && !f.app.toolbox.keepAwake());
}

void homeSession() {
    Fixture f;
    auto& home = f.open<HomeApp>(100);
    auto& usb = f.home;
    assert(!usb.starts && !home.ready() && !home.active());
    f.tap(110, 110, 110);
    assert(!usb.starts); // No writes before a reading.
    f.tap(120, 25, 110);
    assert(usb.starts == 1 && home.active());
    const Input on{false, false, true, 110, 110};
    f.poll(130, on);
    usb.result = HomeResult::Received;
    f.poll(140, on);
    f.poll(150);
    assert(usb.starts == 1 && home.ready()); // A held On cannot cross a reply.
    usb.result = HomeResult::Waiting;
    f.tap(160, 110, 110);
    assert(usb.starts == 2 && !home.ready());
    f.tap(170, 10, 10);
    assert(!home.active() && usb.cancels == 2);
    f.open<HomeApp>(180);
    f.tap(190, 25, 110);
    f.poll(30190);
    assert(!home.active() && !f.app.navigation.awake() && usb.cancels == 3);
    f.poll(30200, {false, true});
    f.poll(30210);
    assert(usb.starts == 3 && !home.ready());
    f.poll(30220, {false, true});
    f.poll(30230);
    assert(usb.starts == 4 && home.active());
    f.displayReady = false;
    f.poll(30240);
    assert(!home.active() && usb.cancels == 4);
    assert(!f.hid.starts && !f.nearby.starts && !f.radios.starts);
}

void musicSession() {
    Fixture f;
    Settings settings;
    settings.sound = settings.saver = 1;
    assert(f.app.navigation.applySettings(settings));
    auto& box = f.app.toolbox;
    auto& music = f.open<MusicApp>();
    assert(f.app.navigation.nativeIndex() + Navigation::firstNative == 19);
    const Input key{false, true};
    const Input touch{false, false, true, 20, 115};
    f.poll(70, key);
    f.poll(80); // Set C5 with KEY2.
    assert(!music.active() && !box.toneHz(80));
    f.poll(85, touch);
    f.poll(90, {false, false, true, 130, 115});
    f.poll(95);
    assert(!music.active());
    f.tap(100, 20, 115);
    assert(music.active() && box.toneHz(100) == 523);
    f.poll(4090, touch);
    f.poll(4100, touch);
    f.poll(4110);
    assert(!music.active() && !box.toneHz(4110));
    f.poll(4120, key);
    f.poll(4130);
    assert(music.active());
    f.poll(8120, key);
    f.poll(8130);
    assert(!music.active()); // Stop released on completion.
    f.tap(8140, 20, 115);
    f.displayReady = false;
    f.poll(8150);
    assert(!music.active() && !box.toneHz(8150));
    f.displayReady = true;
    f.poll(8160);
    assert(!music.active());
    f.tap(8170, 20, 115);
    assert(box.toneHz(8170) == 523);
    f.poll(23170);
    assert(!f.app.navigation.awake() && !music.active());
    f.poll(23180, touch);
    f.poll(23190);
    assert(f.app.navigation.awake() && !music.active());
    f.tap(23200, 20, 115);
    f.tap(23210, 10, 10);
    assert(!music.active() && !box.toneHz(23210));
    f.open<MusicApp>(23220);
    f.tap(23230, 20, 115);
    assert(box.toneHz(23230) == 523); // Draft survives Back.
    assert(!f.radios.starts && !f.nearby.starts && !f.hid.starts);
}

void dailySessions() {
    Fixture f;
    auto& focus = f.open<FocusApp>();
    assert(!focus.active());
    f.tap(70, 190, 50);
    const Input key{false, true};
    f.poll(1500060, key);
    assert(f.app.navigation.awake() && focus.active());
    assert(f.poll(1500070, key));
    f.poll(1500080);
    assert(!focus.active() && f.app.companion.life().xp() == 5);
    f.tap(1500090, 190, 50); // Break completion has no event.
    f.poll(1800080, key);
    assert(f.poll(1800090, key));
    f.poll(1800100);
    assert(!focus.active() && f.app.companion.life().xp() == 5);
    f.tap(1800110, 10, 10);
    auto& motion = f.open<MotionApp>(1800120);
    assert(!motion.active() && !f.starts);
    f.tap(1800130, 190, 50);
    assert(f.starts == 1 && motion.active());
    f.sample = Sample::Fresh;
    f.poll(1800170);
    f.sample = Sample::Pending;
    assert(f.poll(1800270) && !f.dailyMotion.fresh);
    f.sample = Sample::Fresh;
    f.gravity = 1.3f;
    f.poll(1800310);
    assert(!motion.steps()); // Old resting sample cannot arm a step.
    f.gravity = 1;
    f.poll(1800350);
    f.gravity = 1.3f;
    f.poll(1800390);
    assert(motion.steps() == 1);
    f.sample = Sample::Pending;
    f.poll(1830390);
    assert(f.app.navigation.awake());
    f.stopOk = false;
    f.tap(1830400, 190, 50);
    assert(!motion.active() && f.stops == 1);
    f.tap(1830410, 10, 10);
    auto& games = f.open<GamesApp>(1830420);
    f.tap(1830430, 190, 50);
    assert(f.starts == 1 && games.active());
    f.stopOk = true;
    f.poll(1830440);
    assert(f.starts == 2);
    const int stopped = f.stops;
    f.poll(1832920, key);
    assert(f.poll(1832930, key)); // The first drop is never in the middle.
    f.poll(1832940);
    assert(!games.active() && f.app.companion.life().mood() == Mood::Shy);
    assert(f.stops == stopped + 1);
}

void hidLifecycle() {
    Fixture f;
    auto& mouse = f.open<AirMouseApp>();
    assert(!f.hid.starts && !f.gyroStarts);
    f.tap(70, 20, 80);
    assert(!std::strcmp(f.app.toolbox.radioStatus(), "BLE"));
    const Input enable{false, false, true, 150, 80};
    f.poll(80, enable);
    f.hid.state = HidLink::Ready;
    assert(f.poll(90, enable));
    f.poll(100);
    assert(mouse.ready() && !f.gyroStarts && !f.hid.reports);
    f.tap(110, 150, 80);
    assert(mouse.pointing() && f.gyroStarts == 1);
    f.sample = Sample::Fresh;
    f.poll(130);
    assert(f.hid.reports == 1 && f.hid.dx == 2 && f.hid.dy == -4);
    f.sample = Sample::Pending;
    const Input stop{false, false, true, 20, 80};
    f.poll(140, stop);
    f.sample = Sample::Error;
    assert(f.poll(150, stop));
    f.poll(160);
    assert(!mouse.active() && f.hid.starts == 1 && f.hid.stops == 1 && f.stops == 1);
    assert(f.hid.reports == 1);
    f.tap(170, 10, 10);
    auto& media = f.open<MediaApp>(180);
    f.tap(190, 20, 80);
    f.poll(200);
    assert(media.ready());
    f.tap(210, 150, 80);
    f.tap(220, 150, 80);
    assert(f.hid.reports == 3 && f.gyroStarts == 1);
    f.hid.stopOk = false;
    f.poll(30220);
    assert(!f.app.navigation.awake() && media.stopping());
    f.poll(30230);
    assert(f.hid.stops == 3 && !std::strcmp(f.app.toolbox.radioStatus(), "Stopping"));
    f.poll(30240, stop);
    f.poll(30250);
    f.tap(30260, 10, 10);
    f.openTool(6, 30300);
    f.tap(30310, 190, 50, false);
    assert(!f.radios.starts);
    const Input key{false, true};
    f.poll(30320, key);
    f.hid.stopOk = true;
    assert(f.poll(30330, key));
    f.poll(30340);
    assert(!f.radios.starts && !media.stopping());
    f.tap(30350, 190, 50);
    assert(f.radios.starts == 1);
    f.radios.stopOk = false;
    f.tap(30360, 10, 10);
    f.open<AirMouseApp>(30420);
    f.tap(30430, 20, 80, false);
    assert(f.hid.starts == 2);
}

void updateLifecycle() {
    Fixture f;
    auto& updater = f.open<UpdateApp>();
    assert(!f.updates.starts);
    f.tap(70, 50, 110);
    f.poll(40000);
    assert(f.app.navigation.awake() && updater.active());
    const Input install{false, false, true, 150, 110};
    f.poll(40010, install);
    f.updates.result = firmware::State::Verified;
    assert(f.poll(40020, install));
    f.poll(40030);
    assert(!f.updates.installs && updater.state() == firmware::State::Verified);
    f.tap(40040, 10, 10);
    assert(f.updates.cancels == 1 && !updater.active());
    f.open<UpdateApp>(40050);
    f.tap(40060, 50, 110);
    f.poll(40070);
    f.tap(40080, 150, 110);
    assert(f.updates.installs == 1 && updater.state() == firmware::State::Installed);
}

void idleApps() {
    Fixture f;
    auto& scope = f.open<ScopeApp>();
    assert(!f.ports.samples);
    f.tap(70, 190, 50);
    assert(scope.active() && f.ports.samples == 1);
    f.poll(30070, {false, true});
    f.poll(30080);
    assert(!scope.active() && !scope.size() && f.ports.samples == 1);
    f.tap(30090, 10, 10);
    auto& walkie = f.open<WalkieApp>(30150);
    f.tap(30160, 140, 110);
    assert(walkie.active() && !std::strcmp(f.app.toolbox.radioStatus(), "Off"));
    f.poll(50160, {true});
    f.poll(50170);
    f.poll(70160, {true});
    f.poll(70170);
    const Input stop{false, false, true, 10, 80};
    f.poll(90150, stop);
    f.poll(90160, stop);
    f.poll(90170);
    assert(!walkie.active() && !f.radios.starts && !f.hid.starts && !f.nearby.starts);
    assert(f.app.navigation.nativeIndex() == NativeApps::indexOf<WalkieApp>());
}

void librarySession() {
    Fixture f;
    auto& library = f.open<LibraryApp>();
    assert(!f.config.starts);
    auto& nav = f.app.navigation;
    const int id = nav.nativeIndex() + Navigation::firstNative;
    auto& candidate = f.config.candidate;
    candidate.sound = 1;
    candidate.favorites[0] = id;
    std::swap(candidate.order[0], candidate.order[id - 4]);
    f.tap(70, 50, 110);
    const Input confirm{false, false, true, 150, 110};
    f.poll(80, confirm);
    f.config.result = ConfigState::Review;
    assert(f.poll(90, confirm));
    f.poll(100);
    assert(library.reviewing() && !f.app.companion.sound());
    f.tap(110, 150, 110);
    assert(!library.active() && f.app.companion.sound());
    assert(!std::memcmp(&candidate, &nav.settings(), sizeof candidate));
    assert(nav.nativeIndex() == id - Navigation::firstNative);
    f.tap(120, 10, 10);
    assert(nav.screen() == Screen::Category && nav.menuTool(nav.focus()) == id);
    f.open<LibraryApp>(130);
    f.tap(140, 50, 110);
    f.poll(150);
    assert(library.reviewing());
    f.poll(30140, confirm);
    f.poll(30150);
    assert(!library.active() && f.config.cancels == 2);
}

void wanLifecycle() {
    Fixture f;
    f.percent = 75;
    auto& app = f.open<LoRaWanApp>(100);
    assert(f.app.navigation.nativeIndex() + Navigation::firstNative == 22);
    assert(!app.active() && !f.wan.starts);
    f.tap(110, 190, 50);
    f.tap(120, 190, 80);
    assert(app.active() && !std::strcmp(f.app.toolbox.radioStatus(), "LoRaWAN"));
    const Input send{false, false, true, 190, 110};
    f.poll(130, send);
    f.wan.result = WanResult::Joined;
    f.poll(140, send);
    f.poll(150); // A held Send cannot activate on JoinAccept.
    assert(app.state() == LoRaWanApp::State::Joined);
    f.wan.stopOk = false;
    f.poll(30150);
    assert(!app.active() && f.wan.stops == 1 && f.app.toolbox.stopping());
    f.poll(30160);
    assert(f.wan.stops == 2);
    f.wan.stopOk = true;
    f.poll(30170, send);
    f.poll(30180);
    assert(!f.app.toolbox.stopping() && f.wan.starts == 1);
}

void fskLifecycle() {
    Fixture f;
    auto& app = f.open<FskApp>();
    assert(f.app.navigation.nativeIndex() + Navigation::firstNative == 20);
    assert(!app.active() && !f.fsk.starts);
    f.poll(70, {false, false, true, 20, 80});
    f.poll(75, {false, false, true, 100, 80});
    f.poll(80);
    assert(!f.fsk.starts);
    f.poll(85, {false, true});
    f.poll(90);
    assert(app.active() && !std::strcmp(f.app.toolbox.radioStatus(), "FSK"));
    f.fsk.stopOk = false;
    f.poll(30090);
    assert(!app.active() && f.fsk.stops == 1 && f.app.toolbox.stopping());
    f.poll(30091);
    assert(f.fsk.stops == 2);
    f.poll(30100, {false, false, true, 20, 80});
    f.poll(30105);
    assert(!app.active() && f.fsk.starts == 1);
    f.tap(30120, 10, 10);
    uint32_t nextTap = 30130;
    f.openTool(6, nextTap);
    assert(f.app.navigation.screen() == Screen::Radios);
    const Input start{false, false, true, 190, 50};
    f.poll(nextTap + 10, start);
    f.fsk.stopOk = true;
    f.poll(nextTap + 15, start);
    f.poll(nextTap + 20);
    assert(!f.app.toolbox.stopping() && !f.radios.starts);
    f.tap(nextTap + 30, 190, 50);
    assert(f.radios.starts == 1);
}

void chatLifecycle() {
    Fixture f;
    auto& app = f.open<ChatApp>(100, true);
    assert(f.app.navigation.nativeIndex() + Navigation::firstNative == 23);
    assert(!app.active() && !f.chat.starts);
    f.tap(110, 20, 110);
    assert(app.active() && f.chat.demo && !std::strcmp(f.app.toolbox.radioStatus(), "Off"));
    f.tap(120, 200, 80);
    f.tap(130, 80, 80);
    assert(!std::strcmp(app.inbox(), "Ready"));
    f.tap(140, 20, 80);
    assert(!app.active() && !*app.inbox());
    f.open<ChatApp>(145);
    f.tap(150, 80, 110);
    assert(app.live() && !std::strcmp(f.app.toolbox.radioStatus(), "Chat"));
    f.tap(160, 20, 80);
    f.tap(170, 200, 80);
    assert(!app.antenna());
    f.chat.stopOk = false;
    f.poll(30180);
    assert(!app.active() && f.app.toolbox.stopping() && f.chat.stops == 2);
    f.poll(30190);
    assert(f.chat.stops == 3);
    f.chat.stopOk = true;
    f.poll(30200, {false, false, true, 80, 80});
    f.poll(30210);
    assert(!f.app.toolbox.stopping() && f.chat.starts == 2);
}

void meshLifecycle() {
    Fixture f;
    auto& app = f.open<MeshApp>(100, true);
    assert(f.app.navigation.nativeIndex() + Navigation::firstNative == 24);
    assert(!app.active() && !f.mesh.starts && !f.mesh.reads);
    f.tap(110, 75, 110);
    assert(app.active() && !app.live() && !std::strcmp(f.app.toolbox.radioStatus(), "Off"));
    f.tap(120, 200, 110);
    f.tap(130, 25, 110);
    assert(!app.active() && !f.mesh.starts);
    f.open<MeshApp>(135);
    f.tap(140, 25, 110);
    assert(app.role() == MeshRole::Relay && !f.mesh.starts);
    f.tap(150, 75, 110);
    assert(app.active() && f.mesh.starts == 1 && !std::strcmp(f.app.toolbox.radioStatus(), "Mesh"));
    f.mesh.stopOk = false;
    f.poll(30180);
    assert(!app.active() && app.role() == MeshRole::Locked && f.app.toolbox.stopping());
    f.poll(30190);
    assert(f.mesh.stops == 2 && f.mesh.starts == 1);
    f.mesh.stopOk = true;
    f.poll(30200, {false, false, true, 75, 110});
    f.poll(30210);
    assert(!f.app.toolbox.stopping() && f.mesh.starts == 1);
}

void activeBack() {
    for (int id : {menu::id<WalkieApp>, menu::id<ChatApp>, menu::id<MeshApp>}) {
        Fixture f;
        auto& nav = f.app.navigation;
        f.openTool(id, 100, true);
        f.tap(110, 150, 110);
        assert(nav.controls().count > 1);
        assert(!f.radios.starts && !f.mesh.starts && !std::strcmp(f.app.toolbox.radioStatus(), "Off"));
        f.tap(120, 10, 10);
        assert(nav.screen() == Screen::Developer && nav.menuTool(nav.focus()) == id);
        assert(!f.app.toolbox.native.get<ChatApp>().active());
        assert(!f.app.toolbox.native.get<WalkieApp>().active());
        assert(!f.app.toolbox.native.get<MeshApp>().active());
    }
    Fixture f;
    auto& chat = f.open<ChatApp>(100);
    f.tap(110, 100, 110);
    assert(chat.live());
    f.poll(120, {false, false, true, 10, 90});
    f.poll(130, {false, false, true, 90, 90});
    f.poll(140);
    assert(!chat.live() && !chat.antenna() && f.chat.stops == 1);
    auto& nav = f.app.navigation;
    assert(nav.screen() == Screen::Category && nav.menuTool(nav.focus()) == menu::id<ChatApp>);
}

void walkieShortcuts() {
    Fixture f;
    auto& nav = f.app.navigation;
    constexpr int walkie = NativeApps::indexOf<WalkieApp>();
    constexpr int meshtastic = NativeApps::indexOf<MeshtasticApp>();
    constexpr int chat = NativeApps::indexOf<ChatApp>();
    constexpr int setup = NativeApps::indexOf<RadioSettingsApp>();
    Settings reordered;
    std::swap(reordered.order[walkie + Navigation::firstNative - 4], reordered.order[1]);
    std::swap(reordered.order[chat + Navigation::firstNative - 4], reordered.order[2]);
    std::swap(reordered.order[setup + Navigation::firstNative - 4], reordered.order[3]);
    std::swap(reordered.order[meshtastic + Navigation::firstNative - 4], reordered.order[4]);
    reordered.favorites[0] = menu::id<WalkieApp>;
    assert(nav.applySettings(reordered));
    f.tap(90, 150, 110);
    f.tap(100, 50, 50);
    assert(nav.screen() == Screen::Category && !std::strcmp(nav.menuTitle(), "Messages"));
    assert(!nav.demoRoute());
    f.poll(30100);
    assert(!nav.awake());
    f.poll(30110, {false, false, true, 150, 70});
    f.poll(30120);
    assert(nav.awake() && nav.screen() == Screen::Category && !f.chat.starts);
    auto chooseMessage = [&](int app, int now) {
        for (int i = 0; i < 3; ++i) {
            if (nav.menuTool(i) != app + Navigation::firstNative) continue;
            f.tap(now, 100, layout::menuRows[i].y + 10);
            assert(nav.nativeIndex() == app && nav.focus() == 0 && !nav.demoRoute());
            f.tap(now + 10, 10, 10);
            assert(nav.screen() == Screen::Category && nav.focus() == i);
            return;
        }
        assert(false);
    };
    chooseMessage(chat, 30130);
    f.meshtastic.eligible = true;
    chooseMessage(meshtastic, 30150);
    assert(!f.meshtastic.starts && !f.chat.starts);
    f.tap(30170, 10, 10);
    assert(nav.screen() == Screen::Controls && nav.focus() == 0);
    f.open<RadioSettingsApp>(30180);
    assert(nav.nativeIndex() == setup && !f.radioSetup.config.france);
    f.poll(30190, {false, true});
    f.poll(30890, {false, true});
    f.poll(30900);
    assert(nav.screen() == Screen::Launcher && nav.focus() == 0);
    f.open<WalkieApp>(30920);
    assert(nav.nativeIndex() == walkie && nav.demoRoute());
    f.tap(30950, 10, 10);
    assert(nav.screen() == Screen::Developer && nav.focus() == 0);
    assert(!std::memcmp(&nav.settings(), &reordered, sizeof reordered));
    assert(!f.chat.starts && !f.radios.starts && !std::strcmp(f.app.toolbox.radioStatus(), "Off"));
}

void radioSettingsFlow() {
    Fixture f;
    f.open<RadioSettingsApp>(100);
    assert(f.app.navigation.nativeIndex() + Navigation::firstNative == 25);
    assert(!f.radioSetup.config.france && !f.radioSetup.consent.antenna());
    f.tap(110, 150, 115);
    assert(!f.radioSetup.consent.armed());
    f.tap(120, 25, 80);
    f.tap(130, 40, 115);
    assert(f.radioSetup.config.france && f.radioSetup.consent.antenna());
    assert(!f.radioSetup.consent.armed());
    f.tap(140, 150, 115);
    assert(f.radioSetup.consent.armed());
    f.tap(150, 100, 80);
    assert(f.radioSetup.config.spreadingFactor == 8 && !f.radioSetup.consent.antenna());
    f.tap(160, 185, 80);
    assert(f.radioSetup.config.bitRate() == 25 && !f.radioSetup.consent.armed());
    assert(!f.radios.starts && !f.chat.starts && !f.fsk.starts && !f.mesh.starts && !f.wan.starts);
    assert(!std::strcmp(f.app.toolbox.radioStatus(), "Off"));
}

static void pairLifecycle() {
    Fixture f;
    auto& app = f.open<PairApp>(100);
    assert(f.app.navigation.nativeIndex() + Navigation::firstNative == 26);
    assert(app.mode() == PairMode::Idle && !f.pair.starts && !f.pair.removals);
    f.tap(110, 200, 110);
    assert(!f.pair.installs && !f.pair.removals);
    f.tap(120, 25, 110);
    assert(app.mode() == PairMode::Usb && f.pair.starts == 1);
    assert(!std::strcmp(f.app.toolbox.radioStatus(), "Off"));

    // A held Confirm begun before the USB package arrived cannot approve it.
    f.poll(125, {false, false, true, 200, 110});
    f.pair.state = PairState::Review;
    f.poll(130, {false, false, true, 200, 110});
    f.poll(135);
    assert(app.mode() == PairMode::Review && !f.pair.installs);
    f.tap(140, 200, 110);
    assert(app.mode() == PairMode::Confirmed && !f.pair.installs);
    f.displayReady = false;
    f.poll(150);
    assert(app.mode() == PairMode::Idle && f.pair.cancels == 1 && !f.pair.installs);

    f.displayReady = true;
    f.poll(160);
    f.tap(190, 25, 110);
    f.pair.state = PairState::Review;
    f.poll(200);
    f.tap(210, 200, 110);
    f.pair.state = PairState::Approved;
    f.poll(220);
    assert(app.mode() == PairMode::Idle && f.pair.installs == 1);
    f.tap(230, 120, 110);
    assert(app.mode() == PairMode::Remove && !f.pair.removals);
    f.tap(240, 200, 110);
    assert(app.mode() == PairMode::Idle && f.pair.removals == 1);

    f.tap(250, 25, 110);
    f.pair.state = PairState::Review;
    f.poll(260);
    f.tap(270, 200, 110);
    f.poll(90250);
    assert(app.mode() == PairMode::Idle && f.pair.installs == 1);
    f.tap(90260, 25, 110);
    f.tap(90270, 10, 10);
    assert(app.mode() == PairMode::Idle && f.pair.cancels == 4 && f.pair.installs == 1);
}

void meshtasticLifecycle() {
    Fixture f;
    auto& app = f.open<MeshtasticApp>(100);
    assert(f.app.navigation.nativeIndex() + Navigation::firstNative == 27);
    assert(!app.active() && !f.meshtastic.starts);
    f.tap(110, 20, 80);
    assert(!f.meshtastic.starts);
    f.meshtastic.eligible = true;
    f.tap(120, 20, 80);
    assert(app.active() && !std::strcmp(f.app.toolbox.radioStatus(), "Meshtastic"));
    f.meshtastic.stopOk = false;
    f.poll(30140);
    assert(!app.active() && f.app.toolbox.stopping() && f.meshtastic.stops == 1);
    f.poll(30150);
    assert(f.meshtastic.stops == 2);
    f.meshtastic.stopOk = true;
    f.poll(30160, {false, false, true, 20, 80});
    f.poll(30170);
    assert(!f.app.toolbox.stopping() && f.meshtastic.starts == 1);
}

int main() {
    activeBack();
    walkieShortcuts();
    meshtasticLifecycle();
    pairLifecycle();
    radioSettingsFlow();
    meshLifecycle();
    chatLifecycle();
    wanLifecycle();
    fskLifecycle();
    offlineEntry();
    musicSession();
    homeSession();
    librarySession();
    dailySessions();
    hidLifecycle();
    updateLifecycle();
    idleApps();
    sleepBlocked();
    configuration();
    progression();
    controlsAndSystem();
    themeLifecycle();
    themeRadioExclusion();
    radioPulseControls();
    channelControls();
    staleActivation();
    portLifecycle();
    beaconLifecycle();
    radioLifecycle(false);
    radioLifecycle(true);
    companion();
    motionLoss();
    companionDisplayLoss();
    chargeReactions();
    level();
    levelDisplayLoss();
    remoteDisplayLoss();
    powerAndRemote();
}
