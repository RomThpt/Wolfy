#include <cassert>
#include "MusicApp.h"

using namespace wolfy;

int main() {
    MusicApp app;
    int devices = 0;
    auto press = [&](int control, uint32_t now = 0) { return app.update(now, control, devices, "Off"); };
    constexpr int play = 8, slower = 9, faster = 10;
    assert(!app.active() && !app.toneHz(0));
    assert(!press(-1) && !press(11));
    assert(press(play) && !app.active()); // An empty score cannot start.
    const uint16_t pitches[]{523, 587, 659, 698, 784, 880, 988, 1047};
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j <= i; ++j) press(i);
    }
    assert(!app.toneHz(0));
    press(play);
    assert(app.active() && !app.toneHz(0)); // Muted.
    press(play, 50);
    assert(!app.active());
    app.setVolume(2);
    constexpr uint32_t start = UINT32_MAX - 100;
    press(play, start);
    assert(!press(0, start + 5) && !press(faster, start + 10)); // Editing locked.
    for (int i = 0; i < 8; ++i) {
        const auto now = start + i * 500;
        if (i) assert(press(-1, now));
        assert(app.toneHz(now) == pitches[i] && app.toneHz(now + 399) == pitches[i]);
        assert(!app.toneHz(now + 400) && !app.toneHz(now + 499));
    }
    assert(!app.toneHz(start + 4000));
    assert(press(play, start + 4000) && !app.active());

    press(7); // C6 wraps to a rest.
    for (int i = 0; i < 20; ++i) press(slower);
    press(play);
    assert(app.toneHz(6999) == 0 && app.toneHz(6000) == 988);
    assert(press(-1, 7000) && !app.toneHz(7000));
    assert(!press(-1, 7999) && app.active());
    assert(press(-1, 8000) && !app.active());
    for (int i = 0; i < 20; ++i) press(faster);
    press(play);
    assert(!app.toneHz(333) && app.toneHz(334) == 587);
    assert(press(-1, 2000) && app.toneHz(2000) == 988); // Skip missed beats.
    assert(press(-1, 2666) && app.active());
    assert(press(-1, 2667) && !app.active());
    press(play);
    assert(!app.toneHz(UINT32_MAX) && press(-1, UINT32_MAX) && !app.active());
    press(play);
    app.audioFailed();
    assert(!app.active() && !app.toneHz(0));
    press(play);
    assert(app.toneHz(0) == 523);
    app.leave(devices);
    assert(!app.active() && !app.toneHz(0));
}
