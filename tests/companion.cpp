#include "Feedback.h"
#include "MusicApp.h"
#include "Pulse.h"

#include <cassert>
#include <stddef.h>

using namespace wolfy;

static void animation() {
    Companion wolf;
    wolf.enter(0);
    for (uint32_t t = 0; t < 12000; ++t) {
        wolf.update(t, -1, false);
        assert(wolf.frame() < 4);
        assert(wolf.pose() == (t % 3200 >= 3080 ? Pose::Blink : Pose::Idle));
        assert(!wolf.light() && !wolf.beep());
    }
    wolf.update(12000, 50, false);
    assert(wolf.pose() == Pose::Doze);
    wolf.update(13000, 15, false);
    assert(wolf.pose() == Pose::Tired);
    wolf.update(14000, 0, true);
    assert(wolf.pose() == Pose::Charging);
    wolf.update(15000, -1, true);
    assert(wolf.pose() == Pose::Charging);
    wolf.update(16000, -1, false);
    assert(wolf.pose() == Pose::Doze);
    assert(wolf.pet(16001));
    assert(wolf.pose() == Pose::Happy && wolf.frame() == 0);
    wolf.update(17200, 16, false);
    assert(wolf.pose() == Pose::Happy);
    wolf.update(17201, 16, false);
    assert(wolf.pose() == Pose::Idle);

    wolf.enter(18000, true);
    wolf.update(18599, 0, false);
    assert(wolf.pose() == Pose::Wake && wolf.frame() == 3);
    assert(!wolf.light() && !wolf.beep());
    wolf.update(18600, 0, false);
    assert(wolf.pose() == Pose::Tired);
}

static void gestures() {
    Companion wolf;
    assert(!wolf.pet(0) && !wolf.howl(0));
    const uint32_t start = UINT32_MAX - 100;
    wolf.enter(start);
    assert(!wolf.twist(start, 300));
    assert(!wolf.twist(start + 20, 0));
    assert(!wolf.twist(start + 40, NAN));
    assert(!wolf.twist(start + 60, 200));
    assert(!wolf.twist(start + 61, 0));
    wolf.gyroLost();
    assert(!wolf.twist(start + 62, 200));
    assert(!wolf.twist(start + 80, 5));
    assert(!wolf.twist(start + 100, -179));
    assert(wolf.twist(start + 120, -180));
    assert(wolf.pose() == Pose::Run);
    assert(!wolf.twist(start + 400, 0));
    assert(!wolf.twist(start + 420, 180));
    assert(!wolf.twist(start + 800, 0));
    assert(!wolf.twist(start + 820, 200)); // cooldown
    wolf.update(start + 1900, 100, false);
    assert(wolf.pose() == Pose::Idle);
    assert(!wolf.twist(start + 1920, 300)); // still turning
    assert(!wolf.twist(start + 2000, 0));
    assert(!wolf.twist(start + 2300, 300)); // stale sample
    assert(!wolf.twist(start + 2400, 0));
    assert(wolf.twist(start + 2420, 300));
    wolf.leave();
    assert(!wolf.twist(start + 5000, 0));
    assert(!wolf.twist(start + 5020, 180));
}

static void timing() {
    Companion wolf;
    const uint32_t start = UINT32_MAX - 25;
    wolf.enter(start);
    assert(!wolf.sound());
    assert(wolf.howl(start));
    assert(wolf.pose() == Pose::Howl && wolf.light() && !wolf.beep());
    wolf.setSound(true);
    assert(!wolf.beep()); // Enabling sound never replays an earlier event.
    assert(!wolf.pet(start + 349));
    assert(wolf.pet(start + 350));
    assert(wolf.light() && wolf.beep());

    wolf.leave();
    assert(!wolf.light() && !wolf.beep() && wolf.sound());
    wolf.enter(start);
    assert(wolf.howl(start));
    wolf.update(start + 79, 10, true);
    assert(wolf.light() && wolf.beep());
    wolf.update(start + 80, 10, true);
    assert(wolf.light() && !wolf.beep());
    wolf.update(start + 180, 10, true);
    assert(!wolf.light() && !wolf.beep());
    assert(wolf.pose() == Pose::Howl);
    wolf.update(start + 1200, 10, true);
    assert(wolf.pose() == Pose::Charging);
}

struct Expander {
    uint8_t port = 0x55;
    int writes = 0;
    bool readable = true;
    bool acknowledged = true;

    bool read(uint8_t addr, uint8_t reg, uint8_t* value, size_t count) {
        assert(addr == 0x44 && reg == 0x05 && count == 1);
        *value = port;
        return readable;
    }

    bool write(uint8_t addr, uint8_t reg, const uint8_t* value, size_t count) {
        assert(addr == 0x44 && reg == 0x05 && count == 1);
        ++writes;
        port = *value;
        return acknowledged;
    }
};

struct Buzzer {
    int duty = 0, hz = 0;
    bool ok = true, tuneOk = true;

    bool attach(uint16_t frequency) {
        assert(!hz);
        if (!ok) return false;
        hz = frequency;
        return true;
    }

    bool tune(uint16_t frequency) {
        assert(hz);
        if (tuneOk) hz = frequency;
        return tuneOk;
    }

    bool write(uint8_t value) {
        assert(hz);
        if (ok) duty = value;
        return ok;
    }
};

static void musicOutput() {
    MusicApp music;
    Feedback feedback;
    Companion wolf;
    Expander regs;
    Buzzer buzzer;
    auto tick = [&](uint32_t t, int volume) {
        music.setVolume(volume);
        feedback.update(regs, wolf, buzzer, volume, music.toneHz(t));
    };
    music.update(0, 0, regs, "Off");
    music.update(0, 1, regs, "Off");
    music.update(0, 1, regs, "Off");
    music.update(0, 8, regs, "Off");
    tick(0, 3);
    assert(!buzzer.hz && feedback.soundOk() && feedback.quiet());
    wolf.setSound(true);
    buzzer.ok = false;
    tick(1, 1);
    assert(!feedback.soundOk() && feedback.quiet());
    music.audioFailed();
    buzzer.ok = true;
    music.update(10, 8, regs, "Off");
    tick(10, 1);
    assert(buzzer.hz == 523 && buzzer.duty == 12 && feedback.soundOk());
    tick(20, 2);
    assert(buzzer.duty == 40);
    tick(410, 2);
    assert(feedback.quiet());
    tick(510, 3);
    assert(buzzer.hz == 587 && buzzer.duty == 128);
    music.leave(regs);
    buzzer.ok = false;
    tick(520, 3);
    assert(!feedback.quiet() && !feedback.soundOk());
    buzzer.ok = true;
    tick(530, 3);
    assert(feedback.quiet() && feedback.soundOk());
}

static void pulseOutput() {
    Expander regs;
    Buzzer buzzer;
    Companion wolf;
    Feedback feedback;
    Pulse pulse;
    pulse.push(0, -88);
    auto tick = [&](uint32_t t, int volume) {
        feedback.update(regs, wolf, buzzer, volume, pulse.toneHz(t));
    };
    tick(0, 3);
    assert(!buzzer.hz && feedback.quiet());
    wolf.setSound(true);
    tick(680, 1);
    assert(buzzer.hz == 1600 && buzzer.duty == 12 && !feedback.quiet());
    tick(681, 2);
    assert(buzzer.duty == 40);
    tick(714, 3);
    assert(buzzer.duty == 128);
    tick(715, 3);
    assert(feedback.quiet() && !buzzer.duty);

    pulse.push(750, -40);
    tick(880, 2);
    assert(buzzer.hz == 2800 && buzzer.duty == 40);
    wolf.setSound(false);
    tick(881, 2);
    assert(feedback.quiet() && !buzzer.duty);
    wolf.setSound(true);
    tick(1080, 2);
    assert(buzzer.duty == 40);
    pulse = {};
    buzzer.ok = false;
    tick(1081, 2);
    assert(!feedback.quiet());
    buzzer.ok = true;
    tick(1082, 2);
    assert(feedback.quiet() && !buzzer.duty);

    wolf.enter(1100);
    assert(wolf.pet(1100));
    buzzer.tuneOk = false;
    tick(1100, 1);
    assert(!buzzer.duty);
    buzzer.tuneOk = true;
    tick(1101, 1);
    assert(buzzer.hz == 1800 && buzzer.duty == 12);
}

static void outputs() {
    Expander regs;
    Buzzer buzzer;
    Companion wolf;
    Feedback feedback;
    auto tick = [&] { feedback.update(regs, wolf, buzzer, 3, 0); };
    tick();
    tick();
    assert(regs.port == 0xd5 && regs.writes == 1 && !buzzer.duty);

    wolf.enter(0);
    wolf.setSound(true);
    assert(wolf.pet(0));
    regs.readable = false;
    tick();
    assert(regs.writes == 1 && buzzer.duty);
    regs.readable = true;
    regs.acknowledged = false;
    tick();
    assert(regs.port == 0x55 && buzzer.duty);

    regs.port &= ~0x40; // Backlight went off between calls.
    wolf.leave();
    regs.acknowledged = true;
    buzzer.ok = false;
    tick();
    assert(regs.port == 0x95 && buzzer.duty);
    buzzer.ok = true;
    tick();
    assert(!buzzer.duty);

    wolf.enter(500);
    assert(wolf.howl(500));
    tick();
    assert(regs.port == 0x15 && buzzer.duty);
    wolf.setSound(false);
    tick();
    assert(regs.port == 0x15 && !buzzer.duty);
    wolf.update(680, -1, false);
    tick();
    assert(regs.port == 0x95 && !buzzer.duty);
}

int main() {
    musicOutput();
    animation();
    gestures();
    timing();
    outputs();
    pulseOutput();
}
