#include "Screens.h"
#include "Routes.h"

#include <cassert>
#include <string>
#include <vector>

using namespace wolfy;

constexpr Rect display{0, 0, 240, 135};

static bool fits(Rect inner, Rect outer) {
    return outer.contains(inner.x, inner.y) &&
           outer.contains(inner.x + inner.w - 1, inner.y + inner.h - 1);
}

// Check every primitive before the device's clipping could hide an overflow.
struct Canvas {
    struct Text {
        std::string value;
        Rect bounds;
    };
    std::vector<Text> labels;
    Rect outline{};
    uint16_t background = 0;
    int bubbles = 0;
    int bubbleX = 0, bubbleY = 0;
    float size = 1;

    void fillScreen(uint16_t color) { *this = {}; background = color; }
    void setTextSize(float scale) { size = scale; }
    void setTextColor(uint16_t) {}

    void drawString(const char* value, int x, int y) {
        Rect r{x, y, int(std::strlen(value)) * int(6 * size), int(8 * size)};
        assert(fits(r, display));
        for (const auto& t : labels) {
            const auto b = t.bounds;
            assert(x + r.w <= b.x || b.x + b.w <= x || y + r.h <= b.y || b.y + b.h <= y);
        }
        labels.push_back({value, r});
    }

    void fillRect(int x, int y, int w, int h, uint16_t) {
        assert(w > 0 && h > 0 && fits({x, y, w, h}, display));
    }
    void fillRoundRect(int x, int y, int w, int h, int radius, uint16_t color) {
        fillRect(x, y, w, h, color);
        if (radius == 8 && color == ui::amber) {
            assert(!outline.w);
            outline = {x, y, w, h};
        }
    }
    void drawCircle(int x, int y, int r, uint16_t color) {
        fillRect(x - r, y - r, 2 * r + 1, 2 * r + 1, color);
    }
    void fillCircle(int x, int y, int r, uint16_t color) {
        drawCircle(x, y, r, color);
        if (r == 7) {
            ++bubbles;
            bubbleX = x;
            bubbleY = y;
        }
    }

    bool has(const char* value, Rect area = display) const {
        for (const auto& t : labels) {
            if (t.value == value && fits(t.bounds, area)) return true;
        }
        return false;
    }
    void checkFocus(Rect target) const {
        assert(fits(outline, target) && fits(target, outline));
    }
};

static void tap(Navigation& nav, Rect r) {
    nav.update(0, {false, false, true, r.x, r.y});
    nav.update(0, {});
}

static void next(Navigation& nav) {
    nav.update(0, {true});
    nav.update(0, {});
}

static void launcherAndRemote() {
    Canvas c;
    Navigation nav;
    for (auto tile : layout::desktop) {
        renderScreen(c, nav, {}, {}, "", false, "");
        assert(c.has("Menu", layout::desktop[0]) && c.has("Favorites", layout::desktop[1]));
        assert(c.has("-", layout::battery) && c.has("UTC"));
        if (nav.focus() == 3) c.checkFocus(tile);
        next(nav);
    }
    routes::open(nav, 0);
    renderScreen(c, nav, {}, {}, "", false, "Sent");
    assert(c.has("Back", layout::back) && c.has("No remote configured", layout::title));
    assert(!c.has("Sent"));
    c.checkFocus(layout::remote[3]);
    assert(c.has("TV > AC", layout::title));
    next(nav);
    renderScreen(c, nav, {}, {}, "", false, "", {}, true, true, {}, true);
    c.checkFocus(layout::title);
    assert(c.has("AC > TV", layout::title) && c.has("No remote configured", layout::title));
    assert(c.has("Off", layout::remote[0]) && c.has("Fan only", layout::remote[1]));
    assert(c.has("Cool 22 C", layout::remote[2]) && c.has("Cool 24 C", layout::remote[3]));
    for (auto button : layout::remote) {
        next(nav);
        renderScreen(c, nav, {}, {}, "Test TV", true, "");
        c.checkFocus(button);
        assert(c.has("Test TV", layout::title));
        assert(c.has("Power", layout::remote[0]) && c.has("Mute", layout::remote[1]));
        assert(c.has("Vol -", layout::remote[2]) && c.has("Vol +", layout::remote[3]));
    }
    for (const char* status : {"Sent", "Send failed"}) {
        renderScreen(c, nav, {}, {}, "01234567890123456789012345", true, status);
        assert(c.has("012345678901234567...", layout::title) && c.has(status, layout::title));
    }
}

static void deviceTools() {
    Canvas c;
    Navigation nav;
    const char* names[] = {"Ports", "Nearby", "Radios", "Themes"};
    const char* states[] = {"Qwiic", "Sharing off", "Radios off", "Evergreen"};
    for (int i = 0; i < int(std::size(names)); ++i) {
        routes::open(nav, i + 4);
        renderScreen(c, nav, {}, {}, "", false, "");
        assert(c.has(names[i], layout::title) && c.has(states[i]));
        c.checkFocus(Navigation::descriptor(i + 4).controls[0]);
        tap(nav, layout::back);
        renderScreen(c, nav, {}, {}, "", false, "");
        const int row = nav.focus() - layout::menuFirst(nav.focus(), nav.menuSize());
        assert(c.has(names[i], layout::menuRows[row]));
    }
}

static void companionStates() {
    Canvas c;
    Navigation nav;
    Companion wolf;
    tap(nav, layout::desktop[2]);
    wolf.enter(0);
    for (auto button : layout::companion) {
        renderScreen(c, nav, {}, {}, "", false, "", wolf);
        c.checkFocus(button);
        assert(c.has("Back", layout::back) && c.has("Wolfy", layout::title));
        assert(c.has("Pet", layout::companion[0]) && c.has("Howl", layout::companion[1]));
        assert(c.has("Sound off", layout::companion[2]));
        next(nav);
    }
    assert(c.has("Twist", layout::mascot));
    renderScreen(c, nav, {}, {}, "", false, "", wolf, true, false);
    assert(c.has("No gyro", layout::mascot));
    wolf.setSound(true);
    wolf.howl(0);
    renderScreen(c, nav, {}, {}, "", false, "", wolf, false, false);
    assert(c.has("Sound on", layout::companion[2]) && c.has("Unsaved", layout::mascot));
}

static void levelStates() {
    Canvas c;
    Navigation nav;
    Level level;
    routes::open(nav, 1);
    auto draw = [&] { renderScreen(c, nav, {}, level, "", false, ""); };
    draw();
    assert(c.has("Sensor unavailable") && !c.bubbles);
    assert(c.has("Zero", layout::level[0]) && c.has("Reset", layout::level[1]));
    c.checkFocus(layout::level[0]);
    level.update(0, 0, 1);
    draw();
    assert(c.has("Hold still") && !c.bubbles);
    for (int i = 0; i < 8; ++i) level.update(0, 0, 1);
    draw();
    assert(c.has("Centered") && c.bubbles == 1);
    const int cx = c.bubbleX;
    const int cy = c.bubbleY;
    for (int i = 0; i < 8; ++i) level.update(0.5f, -0.5f, std::sqrt(0.5f));
    draw();
    assert(c.has("Tilted") && c.has("+30.0") && c.has("-30.0"));
    assert(c.bubbleX > cx && c.bubbleY < cy);
    for (int i = 0; i < 8; ++i) level.update(-1, 0, 0);
    assert(level.zero());
    draw();
    assert(c.has("Level / Relative") && c.has("Centered"));
    assert(c.bubbleX == cx && c.bubbleY == cy);
    for (int i = 0; i < 8; ++i) level.update(1, 0, 0);
    next(nav);
    draw();
    c.checkFocus(layout::level[1]);
    assert(c.has("+180.0") && c.bubbleX > cx && c.bubbleY == cy);
}

static void batteryStates() {
    Canvas c;
    Navigation nav;
    tap(nav, layout::desktop[3]);
    renderScreen(c, nav, {}, {}, "", false, "");
    assert(c.has("?", layout::battery) && c.has("-", layout::battery));
    int dashes = 0;
    for (const auto& t : c.labels) if (t.value == "-") ++dashes;
    assert(dashes == 4);
    for (const char* status : {"Charging", "Full", "Pre-charge", "Not charging"}) {
        renderScreen(c, nav, {"100%", "65.54 V", status}, {}, "", false, "");
        assert(c.has("100%", layout::battery) && c.has("100%", {4, 35, 116, 96}));
        assert(c.has("65.54 V") && c.has(status));
    }
    renderScreen(c, nav, {"0%", "-", "-"}, {}, "", false, "");
    assert(c.has("0%", layout::battery) && !c.has("?"));
}

static void radioPulse() {
    struct {
        int dbm = -128;
        bool setChannel(int) { return true; }
        bool start(RadioMode) { return true; }
        bool read(int& value) { value = dbm; return true; }
        bool stop() { return true; }
        const char* loraError() { return ""; }
    } receiver;
    struct PulseCanvas : Canvas {
        int bars = 0, ears = 0, ink = 0;
        void fillRect(int x, int y, int w, int h, uint16_t color) {
            Canvas::fillRect(x, y, w, h, color);
            if (w == 2 && y + h == 104 && x >= 10 && x < 160) {
                assert(y >= 80 && (x - 10) % 3 == 0);
                assert(color == (h == 24 ? ui::amber : ui::mint));
                ++bars;
            }
            if (!fits({x, y, w, h}, {119, 38, 40, 40})) return;
            if ((x == 139 || x == 146) && y == 56 && w == 5 && color == ui::amber) ++ears;
            ink += w * h;
        }
    };
    Toolbox box;
    Navigation nav;
    routes::open(nav, 6);
    for (int i = 0; i <= 50; ++i) {
        PulseCanvas c;
        receiver.dbm = i == 50 ? 0 : -128;
        assert(box.radios.update(i * 250, true, i ? -1 : 0, receiver));
        renderScreen(c, nav, {}, {}, "", false, "", {}, true, true, box);
        c.checkFocus(layout::radios[0]);
        assert(c.has("LoRa 868 MHz", layout::title) && c.has("Stop", layout::radios[0]));
        assert(c.has("802.15.4", layout::radios[1]) && c.has("Listening"));
        assert(c.has("Limit >", layout::radios[2]) && c.has("-80", layout::radios[2]));
        assert(c.has("HIGH") == (i == 50));
        assert(c.has(i == 50 ? "0 dBm" : "-128 dBm", {10, 54, 105, 23}));
        assert(c.bars == (i == 50 ? 50 : i + 1));
        assert(c.ink && c.ears == (i == 50 ? 2 : 0));
        assert(c.has("Min") && c.has("Mean") && c.has("Max >"));
        assert(c.has("-128", {10, 115, 50, 13}));
        assert(c.has(i == 50 ? "-125" : "-128", {60, 115, 50, 13}));
        assert(c.has(i == 50 ? "0" : "-128", {110, 115, 50, 13}));
    }
    Canvas c;
    auto press = [&](int control) {
        tap(nav, layout::radios[control]);
        assert(box.radios.update(12501, true, nav.focus(), receiver));
        renderScreen(c, nav, {}, {}, "", false, "", {}, true, true, box);
        c.checkFocus(layout::radios[control]);
    };
    press(3);
    assert(c.has("Peaks >") && c.has("0", {52, 112, 36, 16}) && c.has("--"));
    press(2);
    assert(c.has("-75", layout::radios[2]));
    press(0);
    assert(c.has("LoRa history >") && c.has("LoRa needs antenna"));
    press(3);
    assert(c.has("LoRa 1/1  51 samples >") && c.has("-125") && c.has("LoRa needs antenna"));
    press(1);
    assert(c.has("2.4 GHz") && c.has("Ch 15") && c.has("0 dBm") && c.has("Channel >"));
    assert(c.has("LoRa needs antenna") && c.has("Mean"));
    press(2);
    assert(c.has("Ch 16") && c.has("-- dBm") && c.has("--"));
    press(3);
    assert(c.has("802.15.4 Ch 16  -- dBm") && c.has("-125") && c.has("LoRa needs antenna"));
}

static void customTheme() {
    uint8_t bytes[theme::size];
    std::memcpy(bytes, theme::detail::evergreenHeader, 96);
    std::memset(bytes + 96, 0x44, sizeof bytes - 96);
    // A valid idle sprite with ink only on even rows and columns.
    std::memset(bytes + 96, 0, 3200);
    bytes[96] = 0x40;
    std::memset(bytes + 4, 'W', 23);
    std::memset(bytes + 28, 0, 2); // Black background.
    std::memset(bytes + 34, 0xff, 2); // White accent.
    std::memcpy(bytes + 42, bytes + 30, 2); // Success matches panel.
    const auto crc = theme::detail::crc32(bytes, sizeof bytes - 4);
    for (int i = 0; i < 4; ++i) bytes[52320 + i] = crc >> (8 * i);
    assert(theme::valid(bytes, sizeof bytes));
    theme::apply(bytes);
    radioPulse();

    Navigation nav;
    Canvas c;
    for (int i = 0; i < Navigation::toolCount; ++i) {
        routes::open(nav, i);
        renderScreen(c, nav, {}, {}, "", false, "");
        assert(c.background == 0 && c.has("Back"));
        if (nav.screen() == Screen::Themes) assert(c.has(theme::name()));
        tap(nav, layout::back);
        renderScreen(c, nav, {}, {}, "", false, "");
        assert(c.background == 0 && ui::amber == 0xffff && ui::mint == ui::amber);
        const int row = nav.focus() - layout::menuFirst(nav.focus(), nav.menuSize());
        assert(c.has(nav.menuLabel(nav.focus()), layout::menuRows[row]));
        assert(c.has(">", layout::menuRows[row]));
    }
    theme::apply(nullptr);
    renderScreen(c, nav, {}, {}, "", false, "");
    assert(c.background == theme::color(1) && ui::mint == theme::color(8));
}

static void systemView() {
    Canvas c;
    Navigation nav;
    Toolbox box;
    struct {
        struct {
            SystemReading sample;
            SystemReading read() { return sample; }
        } system;
    } devices;
    nav.update(0, {false, false, true, 110, 0});
    nav.update(0, {false, false, true, 110, 90});
    nav.update(0, {});
    renderScreen(c, nav, {}, {}, "", false, "");
    assert(c.has("Favorites") && c.has("System", layout::remote[3]));
    c.checkFocus(layout::remote[0]);
    tap(nav, layout::remote[3]);
    auto draw = [&](uint32_t t, const char* status) {
        box.native.get<SystemApp>().update(t, -1, devices, status);
        renderScreen(c, nav, {}, {}, "", false, "", {}, true, true, box);
    };
    draw(1, "Stopping");
    assert(c.has("System") && c.has("Unset") && c.has("Stopping") && c.has("-"));
    devices.system.sample = {200 * 1024, 16777216, 42.5f, 90061, 1439};
    draw(1001, "Off");
    assert(c.has("200 KiB") && c.has("16384 KiB") && c.has("42.5 C"));
    assert(c.has("1d 01:01:01") && c.has("23:59") && c.has("Off"));
    tap(nav, layout::back);
    renderScreen(c, nav, {}, {}, "", false, "");
    assert(c.has("System", layout::remote[3]));
    c.checkFocus(layout::remote[3]);
}

static void homeView() {
    struct {
        struct {
            bool start(int, const HomeReading&) { return true; }
            HomeResult poll(HomeReading& reading) {
                reading = {'T', '0', "0123456789abcdef", "12345678"};
                return HomeResult::Received;
            }
            void cancel() {}
        } home;
    } devices;
    Canvas c;
    HomeApp app;
    auto draw = [&](int focus) {
        c.fillScreen(0);
        app.render(c, focus);
        c.checkFocus(HomeApp::descriptor.controls[focus]);
    };
    draw(0);
    assert(c.has("Select Read") && c.has("USB bridge on Mac"));
    app.update(0, 0, devices, "Off");
    draw(1);
    assert(c.has("Cancel"));
    app.update(1, -1, devices, "Off");
    draw(2);
    assert(c.has("Thread   Light OFF") && c.has("Sensor  0123456789abcdef"));
    app.update(2, 1, devices, "Off");
    app.update(3, -1, devices, "Off");
    draw(1);
    assert(c.has("Not confirmed") && c.has("Thread   Light OFF"));
}

static void musicView() {
    Canvas c;
    MusicApp app;
    int fake = 0;
    auto draw = [&](int focus) {
        c.fillScreen(0);
        app.render(c, focus);
        c.checkFocus(MusicApp::descriptor.controls[focus]);
    };
    for (int i = 0; i < MusicApp::descriptor.count; ++i) draw(i);
    assert(c.has("Muted") && c.has("120 BPM") && c.has("Rest") && c.has("Play"));
    app.setVolume(2);
    app.update(0, 0, fake, "Off");
    app.update(0, 8, fake, "Off");
    draw(8);
    assert(c.has("Medium") && c.has("C5") && c.has("Stop"));
    app.audioFailed();
    draw(0);
    assert(c.has("No buzzer") && c.has("Play"));
}

static void messageModes() {
    for (int id : {menu::id<ChatApp>, menu::id<MeshApp>}) {
        for (bool demo : {false, true}) {
            Canvas c;
            Navigation nav;
            Toolbox box;
            routes::open(nav, id, demo);
            box.native.get<ChatApp>().setDemoRoute(nav.demoRoute());
            box.native.get<MeshApp>().setDemoRoute(nav.demoRoute());
            renderScreen(c, nav, {}, {}, "", false, "", {}, true, true, box);
            const auto start = layout::sessionStart[0];
            c.checkFocus(start);
            assert(c.has(demo ? "Start demo" : id == menu::id<ChatApp> ? "Listen" : "Ant OK", start));
            assert(c.has("Radio off") == demo && c.has("Local demo") == demo);
        }
    }
}

static void arrange() {
    Canvas c;
    Navigation nav;
    auto draw = [&] { renderScreen(c, nav, {}, {}, "", false, ""); };
    nav.launcherUtc = 1439;
    draw();
    assert(c.has("23:59", layout::header));
    const auto normal = ui::white;
    routes::open(nav, 4);
    nav.update(0, {false, false, true, 110, 0});
    nav.update(0, {false, false, true, 110, 90});
    nav.update(0, {});
    draw();
    assert(c.has("Setup", layout::controls[4]));
    tap(nav, layout::controls[4]);
    tap(nav, layout::settings[1]);
    draw();
    assert(c.has("Dim colors") && ui::white != normal);
    tap(nav, layout::settings[1]);
    tap(nav, layout::settings[3]);
    draw();
    assert(c.has("UTC 00:00"));
    tap(nav, layout::back);
    tap(nav, layout::settings[5]);
    draw();
    assert(c.has("Sleep 60s"));
    c.checkFocus(layout::sleep[0]);
    tap(nav, layout::back);
    tap(nav, layout::settings[4]);
    draw();
    assert(c.has("5. Ports"));
    for (int i = 0; i < 4; ++i) tap(nav, layout::settings[3]);
    tap(nav, layout::settings[5]);
    draw();
    assert(c.has("10. Ports") && c.has("1: Ports"));
    tap(nav, layout::back);
    tap(nav, layout::back);
    draw();
    assert(c.has("Ports", layout::controls[0]));
    tap(nav, layout::controls[0]);
    assert(nav.screen() == Screen::Ports);
    tap(nav, layout::back);
    draw();
    assert(nav.focus() == 0 && c.has("Ports", layout::controls[0]));
    Navigation restored;
    assert(restored.applySettings(nav.settings()));
    routes::open(restored, 4);
    tap(restored, layout::back);
    assert(restored.screen() == Screen::Category && restored.focus() == 5);
    assert(!std::strcmp(restored.menuLabel(1), "Sensors"));
    renderScreen(c, restored, {}, {}, "", false, "");
    assert(c.has("Ports", layout::menuRows[2]));
    tap(restored, layout::menuRows[2]);
    assert(restored.screen() == Screen::Ports);
    routes::open(restored, 8);
    assert(restored.nativeIndex() == 0);
}

int main() {
    messageModes();
    musicView();
    homeView();
    arrange();
    systemView();
    customTheme();
    radioPulse();
    launcherAndRemote();
    deviceTools();
    companionStates();
    levelStates();
    batteryStates();
}
