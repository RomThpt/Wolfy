#pragma once

#include <cassert>
#include "Navigation.h"

// Exercise the same keys, swipes and hit targets as the device. Callers
// supply the polling clock so app timeout tests can keep exact deadlines.
namespace routes {
using namespace wolfy;

constexpr int category[]{
    2, 3, 5, 5, 3, 1, 1, 5, 5, 3, 3, 4, 3, 3, 2, 2, 5, 5, 5, 4, 1, 2, 1, 0, 0, 5, 5, 0
};
static_assert(std::size(category) == Navigation::toolCount);

constexpr Input contact(Rect rect) {
    return {false, false, true, rect.x + rect.w / 2, rect.y + rect.h / 2};
}

template<class Sample>
void open(const Navigation& nav, int id, Sample sample, bool keys = false, bool demo = false) {
    auto press = [&](Input input) {
        sample(input);
        sample({});
    };
    auto choose = [&](int index) {
        assert(index >= 0 && index < nav.menuSize());
        for (int step = 0; nav.focus() != index; ++step) {
            assert(step < nav.menuSize());
            if (keys) press({true});
            else {
                const bool up = index > nav.focus();
                sample(contact(layout::menuRows[up ? 2 : 0]));
                sample(contact(layout::menuRows[up ? 0 : 2]));
                sample({});
            }
        }
        const int row = index - layout::menuFirst(index, nav.menuSize());
        press(keys ? Input{false, true} : contact(layout::menuRows[row]));
    };
    if (!keys) {
        for (int i = 0; nav.screen() != Screen::Launcher; ++i) {
            assert(i < 4);
            press(contact(layout::back));
        }
    }
    assert(nav.screen() == Screen::Launcher);
    if (keys) assert(nav.focus() == 0);
    press(keys ? Input{false, true} : contact(layout::desktop[0]));
    assert(nav.screen() == Screen::Menu);
    choose(demo ? 5 : category[id]);
    assert(nav.screen() == Screen::Category);
    auto chooseTool = [&](int tool) {
        int i = 0;
        while (i < nav.menuSize() && nav.menuTool(i) != tool) ++i;
        choose(i);
    };
    if (demo || id == menu::id<WalkieApp>) {
        chooseTool(menu::id<WalkieApp>);
        assert(nav.screen() == Screen::Developer);
    }
    chooseTool(id);
    if (id >= Navigation::firstNative) assert(nav.nativeIndex() == id - Navigation::firstNative);
}

inline void open(Navigation& nav, int id, bool demo = false) {
    open(nav, id, [&](Input input) { assert(nav.update(0, input) == Action::None); }, false, demo);
}

} // namespace routes
