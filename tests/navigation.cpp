#include <cassert>
#include "Routes.h"

using namespace wolfy;

constexpr Input key1{true};
constexpr Input key2{false, true};
constexpr Screen screens[]{
    Screen::Remote, Screen::Level, Screen::Battery, Screen::Companion,
    Screen::Ports, Screen::Nearby, Screen::Radios, Screen::Themes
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

    void open(int id, bool keys = true, bool demo = false) {
        routes::open(nav, id, [&](Input input) { sample(input); }, keys, demo);
    }
};

static Screen screen(int tool) {
    return tool < Navigation::firstNative ? screens[tool] : Screen::Native;
}

static void keyNavigation() {
    Rig rig;
    assert(rig.nav.screen() == Screen::Launcher && rig.nav.awake());
    for (int i = 0; i < Navigation::toolCount; ++i) {
        rig.open(i);
        assert(rig.nav.screen() == screen(i));
        if (i == 0) {
            assert(rig.nav.focus() == 3);
            rig.sample(key2);
            rig.sample({}, 699, Action::VolumeUp);
            rig.press(key1);
            assert(rig.nav.focus() == 4);
            rig.press(key2, Action::NextProfile);
            for (auto action : commands) {
                rig.sample(key1);
                rig.sample(key1, 600);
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
            const int count = rig.nav.controls().count;
            for (int j = 0; j < count; ++j) {
                assert(rig.nav.focus() == j);
                rig.press(key2, Action::Activate);
                rig.press(key1);
            }
            assert(rig.nav.focus() == 0);
        }
        rig.sample(key2);
        rig.sample(key2, 699);
        assert(rig.nav.screen() == screen(i));
        rig.sample(key2);
        assert(rig.nav.screen() == Screen::Launcher);
        rig.sample(key2, 1200);
        rig.sample({});
        assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == 0);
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
    for (int i = 0; i < Navigation::toolCount; ++i) {
        rig.open(i, false);
        assert(rig.nav.screen() == screen(i));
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
            const int count = rig.nav.controls().count;
            const Rect* controls = rig.nav.controls().controls;
            for (int j = 0; j < count; ++j) {
                rig.press(contact(controls[j]), Action::Activate);
                assert(rig.nav.focus() == j);
            }
        }
        rig.press(contact(layout::back));
        assert(rig.nav.inMenu() && rig.nav.menuTool(rig.nav.focus()) == i);
    }
    rig.press(contact(layout::back));
    rig.press(contact(layout::back));
    assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == 0);
}

static void cancelGestures() {
    Rig rig;
    rig.open(0);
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
    assert(rig.nav.screen() == Screen::Menu);
    auto noTouch = [&](bool next) {
        rig.sample({next, !next, false, 0, 0, false});
        rig.sample({false, false, false, 0, 0, false});
    };
    noTouch(true);
    noTouch(true);
    noTouch(false);
    noTouch(false);
    assert(rig.nav.screen() == Screen::Remote);
    rig.sample(power); // Recovery in mid-contact must not trigger Power.
    rig.sample({});
    rig.press(power, Action::Power);
}

static void blankAndWake() {
    Rig rig(UINT32_MAX - 1000);
    rig.open(0);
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
        const int tool = i % Navigation::toolCount;
        rig.open(tool);
        assert(rig.nav.screen() == screen(tool));
        rig.sample(key2);
        rig.sample(key2, 700);
        rig.sample({});
        assert(rig.nav.screen() == Screen::Launcher && !rig.nav.focus());
    }
}

static void controlCenter() {
    Rig rig(UINT32_MAX - 100);
    rig.sample(key1);
    rig.sample({true, true}, 700);
    rig.sample({});
    assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == 0);
    rig.sample(key1);
    rig.sample(key1, 699);
    assert(rig.nav.screen() == Screen::Launcher);
    rig.sample(key1);
    rig.sample(key1, 700);
    rig.sample({});
    assert(rig.nav.screen() == Screen::Controls && rig.nav.focus() == 0);
    rig.press(contact(layout::back));
    assert(rig.nav.focus() == 0);
    rig.sample(key1);
    rig.sample({}, 701);
    rig.press(key1);
    rig.press(key2);
    assert(rig.nav.screen() == Screen::Radios);
    rig.press(contact(layout::back));
    assert(rig.nav.screen() == Screen::Controls && rig.nav.focus() == 1);
    rig.press(contact(layout::back));

    const Input start{false, false, true, 120, 10};
    const Input end{false, false, true, 120, 90};
    for (auto cancel : {Input{false, false, true, 148, 72}, Input{false, false, true, 120, 40},
                        Input{false, false, false, 0, 0, false}, key1, key2}) {
        rig.sample(start);
        rig.sample(end);
        rig.sample(cancel);
        rig.sample({});
        assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == 0);
    }
    rig.sample(start);
    rig.sample({false, false, true, 120, 54});
    rig.sample({});
    rig.sample(start, 30000); // Swipe used to wake.
    rig.sample(end);
    rig.sample({});
    assert(rig.nav.screen() == Screen::Launcher && rig.nav.focus() == 0);
    rig.sample(start);
    rig.sample(end);
    assert(rig.nav.screen() == Screen::Launcher);
    rig.sample({});
    assert(rig.nav.screen() == Screen::Controls);
    rig.press(contact(layout::remote[3]));
    assert(rig.nav.nativeIndex() == 0);
    rig.press(contact(layout::back));
    assert(rig.nav.screen() == Screen::Controls && rig.nav.focus() == 3);
    rig.press(contact(layout::back));
    rig.open(1);
    rig.sample(key1);
    rig.sample(key1, 700);
    rig.sample({});
    assert(rig.nav.screen() == Screen::Controls && rig.nav.focus() == 0);
}

static void dragInsidePower() {
    Rig rig;
    rig.open(0);
    // All samples remain inside Power. A failed swipe must never send IR.
    const Input edge{false, false, true, 10, 52};
    const Input partial{false, false, true, 65, 52};
    const Input down{false, false, true, 10, 77};
    auto drag = [&](Input start, Input end, bool reverse = false) {
        rig.sample(start);
        rig.sample(end);
        if (reverse) rig.sample(start);
        rig.sample({});
        assert(rig.nav.screen() == Screen::Remote && rig.nav.focus() == 3);
    };
    drag(edge, partial);
    drag(edge, partial, true);
    drag(edge, down);
    drag(down, edge);
    drag(partial, edge);
    rig.sample(edge);
    rig.sample({false, false, true, 34, 76});
    rig.sample({}, 1, Action::Power); // Inclusive 24 px tap tolerance.
    rig.press(edge, Action::Power);
}

static void gestures() {
    Rig rig;
    rig.open(0);
    const Input edge{false, false, true, 10, 52};
    const Input end{false, false, true, 86, 52};
    for (auto cancel : {Input{false, false, true, 68, 52}, Input{false, false, true, 86, 80},
                        Input{false, false, false, 0, 0, false}, key1, key2}) {
        rig.sample(edge);
        rig.sample(end);
        rig.sample(cancel);
        rig.sample({});
        assert(rig.nav.screen() == Screen::Remote && rig.nav.focus() == 3);
    }
    rig.sample(edge, 30000);
    rig.sample(end);
    rig.sample({});
    assert(rig.nav.screen() == Screen::Remote);
    for (auto screen : {Screen::Category, Screen::Menu, Screen::Launcher}) {
        rig.sample(edge);
        rig.sample(end);
        assert(rig.nav.screen() != screen);
        rig.sample({});
        assert(rig.nav.screen() == screen);
    }
    for (int i = 0; i < 4; ++i) {
        assert(rig.nav.focus() == i);
        rig.press(key1);
    }
    rig.press(contact(layout::desktop[3]));
    assert(rig.nav.screen() == Screen::Battery);
    rig.press(contact(layout::back));
    rig.press(contact(layout::desktop[2]));
    assert(rig.nav.screen() == Screen::Companion);
    rig.sample({false, false, true, 100, 8});
    rig.sample({false, false, true, 100, 80});
    rig.sample({});
    assert(rig.nav.screen() == Screen::Controls);
}

static void settingsDepth() {
    Rig rig;
    rig.open(2, false);
    rig.press(contact(layout::back));
    assert(rig.nav.focus() == 1);
    rig.press(contact(layout::menuRows[0]));
    assert(rig.nav.screen() == Screen::Setup);
    rig.press(contact(layout::settings[5]), Action::Activate);
    assert(rig.nav.screen() == Screen::Sleep);
    rig.press(contact(layout::back));
    assert(rig.nav.screen() == Screen::Setup && rig.nav.focus() == 5);
    rig.press(contact(layout::back));
    assert(rig.nav.screen() == Screen::Category && rig.nav.focus() == 0);
    rig.press(contact(layout::back));
    assert(rig.nav.screen() == Screen::Menu && rig.nav.focus() == 5);

    Settings prefs;
    for (int i = 4; i < Navigation::toolCount; ++i)
        prefs.order[i - 4] = Navigation::toolCount + 3 - i;
    assert(rig.nav.applySettings(prefs));
    for (int i = 0; i < Navigation::toolCount; ++i) rig.open(i, false);
    rig.open(menu::id<WalkieApp>, false);
    rig.press(contact(layout::back));
    rig.press(contact(layout::back));
    assert(rig.nav.focus() == rig.nav.menuSize() - 1);
    assert(!std::strcmp(rig.nav.menuLabel(rig.nav.focus()), "Developer"));
    for (int i : {menu::id<ChatApp>, menu::id<MeshApp>}) {
        rig.sample(key2);
        rig.sample({}, 700);
        rig.open(i, true, true);
        assert(rig.nav.demoRoute() && rig.nav.controls().count == 1);
    }
}

int main() {
    settingsDepth();
    dragInsidePower();
    gestures();
    controlCenter();
    keyNavigation();
    touchNavigation();
    cancelGestures();
    blankAndWake();
    repeatedUse();
}
