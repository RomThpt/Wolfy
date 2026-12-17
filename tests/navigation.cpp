#include <cassert>
#include "Navigation.h"

using namespace wolfy;

constexpr Input key1{true};
constexpr Input key2{false, true};
constexpr Screen screens[]{
    Screen::Remote, Screen::Level, Screen::Battery, Screen::Companion,
    Screen::Ports, Screen::Nearby, Screen::Radios
};
constexpr Action reactions[]{Action::Pet, Action::Howl, Action::Sound};
constexpr Action commands[]{
    Action::Power, Action::Mute, Action::VolumeDown, Action::VolumeUp
};

static Input contact(Rect rect) {
    return {false, false, true, rect.x + rect.w / 2, rect.y + rect.h / 2};
}

struct Rig {
    uint32_t now;
    Navigation nav;

    explicit Rig(uint32_t start = 0) : now(start), nav(start) {}

    void sample(Input input, uint32_t elapsed = 1, Action expected = Action::None) {
        now += elapsed;
        assert(nav.update(now, input) == expected);
    }

    void press(Input input, Action expected = Action::None) {
        sample(input);
        sample({}, 50, expected);
    }
};

static void keyNavigation() {
    Rig rig;
    assert(rig.nav.screen() == Screen::Launcher && rig.nav.awake());
    for (int i = 0; i < int(std::size(screens)); ++i) {
        assert(rig.nav.focus() == i);
        rig.press(key2);
        assert(rig.nav.screen() == screens[i]);
        if (i == 0) {
            assert(rig.nav.focus() == 3);
            rig.sample(key2);
            rig.sample({}, 699, Action::VolumeUp);
            for (auto action : commands) {
                rig.sample(key1);
                rig.sample(key1, 1200);
                rig.sample({});
                rig.press(key2, action);
            }
        } else if (i == 1) {
            rig.sample({}, 60000);
            assert(rig.nav.awake());
            rig.press(key2, Action::Zero);
            rig.press(key1);
            rig.press(key2, Action::Reset);
            rig.press(key1);
            assert(rig.nav.focus() == 0);
        } else if (i == 2) {
            rig.press(key1);
            rig.press(key2);
            assert(rig.nav.screen() == Screen::Battery);
        } else if (i == 3) {
            for (auto action : reactions) {
                rig.press(key2, action);
                rig.press(key1);
            }
            assert(rig.nav.focus() == 0);
        } else {
            const int count = i == 4 ? 4 : 2;
            for (int j = 0; j < count; ++j) {
                assert(rig.nav.focus() == j);
                rig.press(key2, Action::Activate);
                rig.press(key1);
            }
            assert(rig.nav.focus() == 0);
        }
        rig.sample(key2);
        rig.sample(key2, 699);
        assert(rig.nav.screen() == screens[i]);
        rig.sample(key2);
        assert(rig.nav.screen() == Screen::Launcher);
        rig.sample(key2, 1200);
        rig.sample({});
        assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == i);
        rig.press(key1);
    }
    assert(rig.nav.focus() == 0);

    // Polling can miss the threshold while the button is still down.
    rig.sample(key2);
    rig.sample({}, 701);
    assert(rig.nav.screen() == Screen::Launcher);
    rig.press(key2);
    rig.sample(key2);
    rig.sample({}, 700);
    assert(rig.nav.screen() == Screen::Launcher);
}

static void touchNavigation() {
    Rig rig;
    rig.press(contact(layout::back));
    assert(rig.nav.screen() == Screen::Launcher);
    for (int i = 0; i < int(std::size(screens)); ++i) {
        if (i == 4) {
            rig.press(contact(layout::page));
            assert(rig.nav.more() && rig.nav.focus() == 4);
            rig.press(contact(layout::remote[3]));
            assert(rig.nav.more() && rig.nav.focus() == 4);
        }
        rig.press(contact(i < 4 ? layout::tools[i] : layout::remote[i - 4]));
        assert(rig.nav.screen() == screens[i]);
        if (i == 0) {
            assert(rig.nav.focus() == 3);
            for (int j = 0; j < 4; ++j) {
                auto finger = contact(layout::remote[j]);
                rig.sample(finger);
                rig.sample(finger, 2000);
                rig.sample({}, 1, commands[j]);
                assert(rig.nav.focus() == j);
            }
        } else if (i == 1) {
            rig.press(contact(layout::level[0]), Action::Zero);
            rig.press(contact(layout::level[1]), Action::Reset);
        } else if (i == 3) {
            for (int j = 0; j < 3; ++j) {
                rig.press(contact(layout::companion[j]), reactions[j]);
            }
            rig.sample(contact(layout::companion[2]));
            rig.sample(contact(layout::companion[0]));
            rig.sample({});
        } else if (i >= 4) {
            const int count = i == 4 ? 4 : 2;
            for (int j = 0; j < count; ++j) {
                rig.press(contact(i == 4 ? layout::remote[j] : layout::level[j]), Action::Activate);
                assert(rig.nav.focus() == j);
            }
        }
        rig.press(contact(layout::back));
        assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == i);
    }
    rig.press(contact(layout::page));
    assert(!rig.nav.more() && rig.nav.focus() == 0);
}

static void cancelGestures() {
    Rig rig;
    rig.press(key2);
    auto power = contact(layout::remote[0]);
    auto outside = power;
    outside.x = layout::remote[0].x + layout::remote[0].w;
    rig.sample(power);
    rig.sample(outside);
    rig.sample(power);
    rig.sample({});
    rig.sample(outside);
    rig.sample(power);
    rig.sample({});
    rig.sample(power);
    rig.sample(contact(layout::remote[1]));
    rig.sample({});
    assert(rig.nav.focus() == 3);

    rig.sample(power);
    rig.sample(key2);
    rig.sample({});
    rig.sample(key2);
    rig.sample({true, true});
    rig.sample(key2);
    rig.sample({});
    rig.sample(key2);
    rig.sample(key2, 700);
    rig.sample(power);
    rig.sample({});
    assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == 0);

    rig.sample(power);
    auto missing = power;
    missing.touchAvailable = false;
    rig.sample(missing);
    assert(rig.nav.screen() == Screen::Launcher);
    missing.key2 = true;
    rig.sample(missing);
    missing.key2 = false;
    rig.sample(missing);
    assert(rig.nav.screen() == Screen::Remote);
    rig.sample(power); // Recovery in mid-contact must not trigger Power.
    rig.sample({});
    rig.press(power, Action::Power);
}

static void blankAndWake() {
    Rig rig(UINT32_MAX - 1000);
    rig.press(key2);
    rig.sample({}, 29999);
    assert(rig.nav.awake());
    rig.sample({});
    assert(!rig.nav.awake());
    auto power = contact(layout::remote[0]);
    rig.sample(power);
    assert(rig.nav.awake());
    rig.sample(power, 2000);
    rig.sample({});
    rig.sample(key1, 30000); // Idle deadline and first press in the same frame.
    rig.sample({});
    assert(rig.nav.awake() && rig.nav.focus() == 3);
    rig.sample({}, 30000);
    rig.sample(key2);
    rig.sample(key2, 700);
    rig.sample({});
    assert(rig.nav.awake() && rig.nav.screen() == Screen::Remote);
    rig.press(key2, Action::VolumeUp);

    Rig wrap(UINT32_MAX - 200);
    wrap.press(key2);
    wrap.sample(key2);
    wrap.sample({}, 700);
    assert(wrap.nav.screen() == Screen::Launcher);
}

static void repeatedUse() {
    Rig rig;
    for (int i = 0; i < 50; ++i) {
        const int tool = i % std::size(screens);
        rig.press(key2);
        assert(rig.nav.screen() == screens[tool]);
        rig.sample(key2);
        rig.sample(key2, 700);
        rig.sample({});
        assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == tool);
        rig.press(key1);
    }
}

int main() {
    keyNavigation();
    touchNavigation();
    cancelGestures();
    blankAndWake();
    repeatedUse();
}
