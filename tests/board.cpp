#include <cassert>
#include <cstring>
#include "Board.h"

using namespace wolfy;

struct Bus {
    bool queued = true;
    bool stopped = false;
    int error = 0;
    size_t received = 2;
    int value = 5;

    void beginTransmission(uint8_t) {}
    size_t write(uint8_t) { return queued ? 1 : 0; }
    size_t write(const uint8_t*, size_t count) { return count; }
    int endTransmission(bool stop) { stopped = stop; return error; }
    size_t requestFrom(uint8_t, size_t) { return received; }
    int read() { return value; }
};

void checkedTransfers() {
    Bus bus;
    Registers<Bus> regs(bus);
    uint8_t bytes[2]{};
    assert(regs.read(0x55, 0x08, bytes, 2));
    assert(!bus.stopped && bytes[0] == 5 && bytes[1] == 5);
    assert(regs.write(0x44, 5, bytes, 1));
    assert(bus.stopped);
    bus.error = 2;
    assert(!regs.read(0x38, 2, bytes, 2));
    assert(!regs.write(0x44, 5, bytes, 1));
    bus.error = 0;
    bus.received = 1;
    assert(!regs.read(0x55, 8, bytes, 2));
    bus.received = 2;
    bus.value = -1;
    assert(!regs.read(0x55, 8, bytes, 2));
    bus.queued = false;
    assert(!regs.read(0x55, 8, bytes, 2));
    assert(bus.stopped);
}

struct Panel {
    bool keysOk = true;
    bool touchOk = true;
    uint8_t port = 3;
    uint8_t contact[5]{0, 0, 24, 0, 40}; // Menu

    bool read(uint8_t address, uint8_t reg, uint8_t* bytes, size_t count) {
        if (address == 0x43) {
            assert(reg == 15 && count == 1);
            bytes[0] = port;
            return keysOk;
        }
        assert(address == 0x38 && reg == 2 && count == 5);
        std::memcpy(bytes, contact, count);
        return touchOk;
    }
};

void landscape() {
    Panel panel;
    Controls controls;
    panel.contact[0] = 1;
    for (int x = 0; x <= 134; x += 134) {
        for (int y = 0; y <= 239; y += 239) {
            panel.contact[2] = x;
            panel.contact[4] = y;
            const auto input = controls.poll(0, panel);
            assert(input.touch && input.touchAvailable);
            assert(input.x == y && input.y == 134 - x);
        }
    }
    panel.contact[2] = 135;
    assert(!controls.poll(1, panel).touchAvailable);
    panel.contact[2] = 0;
    panel.contact[0] = 2;
    assert(!controls.poll(2, panel).touchAvailable);
}

void faults() {
    Panel panel;
    Controls controls;
    Navigation nav;
    auto tick = [&](uint32_t t) { assert(nav.update(t, controls.poll(t, panel)) == Action::None); };

    panel.contact[0] = 1;
    tick(0);
    panel.touchOk = false;
    tick(5);
    panel.touchOk = true;
    tick(10);
    panel.contact[0] = 0;
    tick(15);
    assert(nav.screen() == Screen::Launcher);

    panel.touchOk = false;
    panel.port = 1;
    tick(30);
    tick(50);
    panel.keysOk = false;
    tick(60);
    panel.keysOk = true;
    tick(70);
    tick(100);
    panel.port = 3;
    tick(110);
    tick(130);
    assert(nav.screen() == Screen::Launcher);

    panel.port = 2;
    tick(140);
    panel.port = 3;
    tick(145);
    panel.port = 2;
    tick(150);
    tick(169);
    assert(nav.focus() == 0);
    tick(170);
    assert(nav.focus() == 1);
    panel.keysOk = false;
    tick(180);
    panel.touchOk = true;
    tick(185); // Touch recovers with a neutral sample.
    panel.contact[0] = 1;
    tick(190);
    panel.contact[0] = 0;
    tick(200);
    assert(nav.screen() == Screen::Menu);
}

void stuckTouchAfterFault() {
    Panel panel;
    Controls controls;
    Navigation nav;
    auto tick = [&](uint32_t t) { assert(nav.update(t, controls.poll(t, panel)) == Action::None); };
    panel.contact[0] = 1;
    tick(0);
    panel.touchOk = false;
    tick(5);
    panel.touchOk = true;
    tick(10);
    panel.port = 2;
    tick(20);
    tick(40);
    assert(nav.focus() == 1);
    panel.port = 3;
    tick(45);
    tick(65);
    panel.port = 1;
    tick(70);
    tick(90);
    panel.port = 3;
    tick(100);
    tick(120);
    assert(nav.screen() == Screen::Controls);
}

void overlap(bool asleep, bool simultaneousRelease) {
    Panel panel;
    Controls controls;
    Navigation nav;
    uint32_t t = asleep ? 30000 : 0;
    auto tick = [&]() {
        assert(nav.update(t, controls.poll(t, panel)) == Action::None);
        t += 10;
    };
    tick();
    panel.contact[0] = 1;
    tick();
    panel.port = 1;
    if (!simultaneousRelease) tick();
    panel.contact[0] = 0;
    tick();
    tick();
    tick();
    panel.port = 3;
    tick();
    tick();
    tick();
    assert(nav.awake() && nav.screen() == Screen::Launcher);
}

void stopWhileDebouncing() {
    Panel panel;
    Controls controls;
    Navigation nav;
    auto tick = [&](uint32_t t, Action action = Action::None) {
        assert(nav.update(t, controls.poll(t, panel)) == action);
    };
    panel.contact[0] = 1;
    panel.contact[4] = 140; // Favorites
    tick(0);
    panel.contact[0] = 0;
    tick(5);
    panel.contact[0] = 1;
    panel.contact[4] = 50; // Themes
    tick(10);
    panel.contact[0] = 0;
    tick(15);
    assert(nav.screen() == Screen::Themes);
    panel.port = 1;
    tick(20);
    tick(40);
    panel.port = 3;
    tick(45);
    tick(65, Action::Activate);
    nav.cancelActivation(); // Mode changed on USB start.

    panel.port = 1;
    tick(70);
    nav.cancelActivation(); // Session ends before Stop finishes debouncing.
    tick(80);
    tick(90);
    panel.port = 3;
    tick(95);
    tick(115);
    panel.port = 1;
    tick(120);
    tick(140);
    panel.port = 3;
    tick(145);
    tick(165, Action::Activate);
}

void timerWake() {
    Panel panel;
    Controls controls;
    controls.waitForNeutral();
    Navigation nav;
    auto tick = [&](uint32_t t) { assert(nav.update(t, controls.poll(t, panel)) == Action::None); };
    panel.port = 1;
    panel.contact[0] = 1;
    tick(0);
    tick(50);
    panel.port = 3;
    tick(60);
    tick(90);
    panel.contact[0] = 0;
    tick(100);
    assert(nav.screen() == Screen::Launcher);
    panel.contact[0] = 1;
    tick(110);
    panel.contact[0] = 0;
    tick(120);
    assert(nav.screen() == Screen::Menu);
}

int main() {
    timerWake();
    stopWhileDebouncing();
    checkedTransfers();
    landscape();
    faults();
    stuckTouchAfterFault();
    overlap(false, false);
    overlap(false, true);
    overlap(true, false);
    overlap(true, true);
}
