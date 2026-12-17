#include <cassert>
#include <deque>
#include <string>
#include <vector>
#include "UpdateApp.h"

using namespace wolfy;
using namespace wolfy::firmware;

struct Port {
    std::deque<uint8_t> bytes;
    std::string reply;
    int available() { return int(bytes.size()); }
    int read() {
        const auto first = bytes.front();
        bytes.pop_front();
        return first;
    }
    size_t print(const char* line) {
        reply = line;
        return reply.size();
    }
};

struct Flash {
    std::vector<uint8_t> image;
    int beginCount = 0, selected = 0, aborted = 0;
    bool valid = true, writable = true;
    bool authenticate(const Header& h) { return h.bytes[64] == 42; }
    bool begin() { ++beginCount; return writable; }
    bool append(const uint8_t* bytes, size_t count) {
        image.insert(image.end(), bytes, bytes + count);
        return true;
    }
    bool verify(const Header& h) { return valid && h.matchesBuild(image.data()); }
    bool select() { ++selected; return true; }
    void abort() { ++aborted; }
};

struct Fixture {
    Receiver receiver;
    Flash flash;
    Port port;

    Fixture() {
        receiver.start();
        auto& b = port.bytes;
        b.resize(128 + 384);
        constexpr char magic[] = "WUP1:ArduinoNessoN1";
        std::copy(magic, magic + sizeof magic, b.begin());
        b[20] = 100;
        b[24] = 2;
        b[28] = 128;
        b[29] = 1;
        b[64] = 42;
        b[128] = 0xe9;
        b[129] = 1;
        b[140] = 13;
        b[151] = 1;
        b[160] = 0x32;
        b[161] = 0x54;
        b[162] = 0xcd;
        b[163] = 0xab;
        constexpr char marker[] = "Wolfy:Nesso-N1:build=2";
        std::copy(marker, marker + sizeof marker, b.begin() + 228);
    }
    State poll(uint32_t now = 0) { return receiver.poll(now, port, flash); }
};

struct Devices {
    struct {
        int starts = 0, installs = 0, cancels = 0;
        bool start() { ++starts; return true; }
        State poll(uint32_t) { return State::Verified; }
        int percent() { return 100; }
        uint32_t release() { return UINT32_MAX; }
        void cancel() { ++cancels; }
        State install() { ++installs; return State::Installed; }
    } updates;
};

struct Canvas {
    float size = 0;
    void setTextColor(uint16_t) {}
    void setTextSize(float s) { size = s; }
    void drawString(const char* text, int x, int y) {
        assert(x >= 0 && x + std::strlen(text) * size * 6 <= 240);
        assert(y >= 32 && y + size * 8 <= 135);
    }
    void fillRoundRect(int, int, int, int, int, uint16_t) {}
};

int main() {
    Fixture good;
    assert(good.poll() == State::Receiving && good.port.reply == "READY\n");
    assert(good.flash.beginCount == 0);
    assert(good.poll() == State::Receiving && good.port.reply == "NEXT\n");
    assert(good.receiver.percent() == 66 && good.receiver.install(good.flash) == State::Receiving);
    assert(good.poll() == State::Verified && good.port.reply == "CHECKED\n");
    assert(good.flash.selected == 0 && good.flash.image.size() == 384);
    assert(good.receiver.install(good.flash) == State::Installed && good.flash.selected == 1);

    for (int offset : {6, 23, 24, 31, 64, 128, 140, 160}) {
        Fixture bad;
        bad.port.bytes[offset] ^= 0x03; // Version 2 becomes 1.
        bad.poll();
        assert(bad.poll() == State::Failed && bad.flash.beginCount == 0);
    }
    for (int mode = 0; mode < 4; ++mode) {
        Fixture bad;
        if (mode == 0) bad.flash.valid = false;
        if (mode == 1) bad.flash.writable = false;
        if (mode == 2) bad.port.bytes.push_back(1);
        if (mode == 3) bad.port.bytes[228]++;
        bad.poll();
        bad.poll();
        assert(bad.poll() == State::Failed && bad.flash.aborted == 1);
        assert(bad.receiver.install(bad.flash) == State::Failed && bad.flash.selected == 0);
    }
    Fixture interrupted;
    interrupted.poll();
    interrupted.poll();
    interrupted.port.bytes.clear();
    assert(interrupted.poll(4999) == State::Receiving);
    assert(interrupted.poll(5000) == State::Timeout && interrupted.flash.aborted == 1);
    assert(interrupted.flash.selected == 0);

    Devices devices;
    auto& usb = devices.updates;
    NativeRegistry<UpdateApp> apps;
    Canvas canvas;
    auto tick = [&](int index, int button, uint32_t now = 0) {
        apps.update(index, now, button, devices, "Off");
        apps.render(index, canvas, button);
        return apps.get<UpdateApp>().state();
    };
    assert(tick(0, 0) == State::Idle && tick(0, 1) == State::Idle && !usb.starts);
    for (int i = 0; i < 50; ++i) {
        assert(tick(0, 0) == State::Receiving);
        assert(tick(-1, -1) == State::Idle);
        assert(tick(0, 0) == State::Idle);
    }
    assert(usb.starts == 50 && usb.cancels == 50);
    tick(0, 0);
    assert(tick(0, 0) == State::Cancelled);
    tick(0, 0);
    assert(tick(0, 1, 120000) == State::Timeout);
    tick(0, 0);
    assert(tick(0, 1) == State::Verified);
    assert(tick(0, 1, 30000) == State::Timeout && !usb.installs);
    tick(0, 0);
    tick(0, -1);
    assert(tick(0, 1) == State::Installed && usb.installs == 1);
    tick(-1, -1);
    tick(0, -1);
    assert(tick(0, 0) == State::Installed && usb.starts == 54);
}
