#include <cassert>
#include <string>
#include <vector>
#include "LibraryApp.h"
#include "Navigation.h"

using namespace wolfy;

struct Port {
    std::string input, output;
    size_t index = 0;
    bool available() const { return index < input.size(); }
    int read() { return uint8_t(input[index++]); }
    size_t write(const uint8_t* bytes, size_t count) {
        output.append(reinterpret_cast<const char*>(bytes), count);
        return count;
    }
    size_t print(const char* line) {
        output += line;
        return std::strlen(line);
    }
};

static void populatedSettings() {
    // Older backups still work after an append. A registry too small for
    // an assigned favorite or moved tool must reject the new record.
    Navigation nav;
    Settings settings;
    assert(settings.valid(9) && settings.valid(Navigation::toolCount));
    const auto last = Navigation::toolCount - 1;
    settings.favorites[0] = last;
    std::swap(settings.order[0], settings.order[last - 4]);
    settings.sound = settings.saver = 1;
    assert(!settings.valid(last) && nav.applySettings(settings));
    ConfigSerial usb;
    Port port;
    port.input = "GET1\n";
    assert(usb.poll(port, nav) == ConfigState::Exported);
    port.input = "PUT1\n" + port.output;
    port.index = 0;
    usb = {};
    Navigation restored;
    assert(usb.poll(port, restored) == ConfigState::Review && usb.apply(restored));
    assert(!std::memcmp(&restored.settings(), &settings, sizeof settings));
}

static void protocol() {
    Navigation nav;
    ConfigSerial usb;
    Port port;
    port.input = "GET1\n";
    assert(usb.poll(port, nav) == ConfigState::Exported);
    const auto file = port.output;
    assert(file.size() == 49 && file.substr(0, 4) == "WFS1");
    assert(file.substr(45) == "\xa3\xff\x7d\x87"); // Same default vector in Studio.
    Settings changed;
    changed.dim = 1;
    assert(nav.applySettings(changed));
    usb = {};
    port = {};
    port.input = "PUT1\n" + file.substr(0, 48);
    assert(usb.poll(port, nav) == ConfigState::Waiting && !usb.apply(nav));
    port.input += file.back();
    assert(usb.poll(port, nav) == ConfigState::Review && port.output == "REVIEW\n");
    assert(nav.settings().dim && usb.apply(nav) && !nav.settings().dim && !usb.apply(nav));

    std::string invalid = file;
    invalid[9] = invalid[10]; // Duplicate favorite with a correct checksum.
    const auto crc = theme::detail::crc32(reinterpret_cast<const uint8_t*>(invalid.data()), 45);
    for (int i = 0; i < 4; ++i) invalid[45 + i] = char(crc >> (8 * i));
    for (const auto& request : {std::string("BAD1\n"), "GET1\nx" + file, "PUT1\n" + invalid,
                                "PUT1\n" + file + "x", "PUT1\n" + file.substr(0, 48) + "x"}) {
        usb = {};
        port = {};
        port.input = request;
        assert(usb.poll(port, nav) == ConfigState::Failed && port.output == "ERR\n");
        assert(!usb.apply(nav));
    }
}

struct Devices {
    struct {
        const char* slotName(int i) const { return i == 0 ? "A very long theme title" : nullptr; }
        bool selectSlot(int i) { assert(i == 0); ++selections; return true; }
        int selections = 0;
    } themes;
    struct {
        bool start() { ++starts; return true; }
        ConfigState poll() const { return state; }
        bool apply() { ++applied; return true; }
        void cancel() { ++cancelled; }
        ConfigState state = ConfigState::Waiting;
        int starts = 0, applied = 0, cancelled = 0;
    } config;
};

struct Canvas {
    float size = 0;
    std::vector<std::string> labels;
    void setTextSize(float s) { size = s; }
    void setTextColor(uint16_t) {}
    void fillRoundRect(int, int, int, int, int, uint16_t) {}
    void drawString(const char* text, int x, int y) {
        Rect box = labels.empty() ? Rect{4, 33, 232, 22} : LibraryApp::descriptor.controls[labels.size() - 1];
        assert(box.contains(x, y));
        assert(box.contains(x + int(std::strlen(text)) * int(6 * size) - 1, y + int(8 * size) - 1));
        labels.emplace_back(text);
    }
};

static auto view(const LibraryApp& app) {
    Canvas c;
    app.render(c, 0);
    return c.labels;
}

static void sessions() {
    static_assert(LibraryApp::descriptor.valid());
    Devices devices;
    auto& usb = devices.config;
    LibraryApp app;
    assert(!app.update(0, 2, devices, "Stopping"));
    assert(app.update(0, -1, devices, "Off") && !app.active() && !usb.starts);
    assert(view(app)[1] == "A  A very long theme title");
    app.update(0, 1, devices, "Off");
    assert(!devices.themes.selections && view(app)[0] == "Cannot select theme");
    app.update(0, 0, devices, "Off");
    assert(devices.themes.selections == 1);
    auto step = [&](int pressed, uint32_t now = 1) { return app.update(now, pressed, devices, "Off"); };
    assert(step(2) && app.active() && view(app)[3] == "Cancel");
    assert(!step(0) && devices.themes.selections == 1);
    usb.state = ConfigState::Review;
    assert(step(3) && app.reviewing() && !usb.applied);
    assert(step(2) && !app.active() && !step(3) && !usb.applied);
    assert(step(2) && step(-1) && step(3) && usb.applied == 1);
    assert(view(app)[0] == "Settings applied");
    assert(step(2) && step(-1));
    app.leave(devices);
    assert(!app.active() && !app.reviewing() && usb.cancelled == 3);
    assert(step(3) && !step(3) && usb.applied == 1);
    assert(step(2, UINT32_MAX) && step(-1) && step(3, 29999));
    assert(!app.active() && usb.applied == 1 && view(app)[0] == "Timed out");
    usb.state = ConfigState::Exported;
    assert(step(2) && step(-1) && !app.active() && view(app)[0] == "Settings sent");
}

int main() {
    populatedSettings();
    protocol();
    sessions();
}
