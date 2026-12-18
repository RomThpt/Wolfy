#include <cassert>
#include "AppSDK.h"

using namespace wolfy;

constexpr Rect overlapping[]{{0, 32, 60, 32}, {0, 50, 60, 32}};
constexpr Rect onHeader[]{{0, 31, 230, 32}};
static_assert(!AppDescriptor{"Bad", overlapping}.valid());
static_assert(!AppDescriptor{"Bad", onHeader}.valid());
static_assert(!AppDescriptor{"A Longer Title!"}.valid());

struct Counter {
    static constexpr AppDescriptor descriptor{"Counter", layout::level};
    int clicks = 0;
    bool update(uint32_t, int pressed, int&, const char*) {
        if (pressed == 0) ++clicks;
        if (pressed == 1) clicks = 0;
        return pressed >= 0;
    }
    void leave(int& exits) { ++exits; }
    void render(int& value, int) const { value = clicks; }
};
struct Other : Counter {
    static constexpr AppDescriptor descriptor{"Other", layout::remote};
};

int main() {
    NativeRegistry<Counter, Other> registry;
    static_assert(registry.descriptors[0].count == 2 && registry.descriptors[1].count == 4);
    int exits = 0, drawn = -1;
    auto update = [&](int index, int pressed = -1) {
        return registry.update(index, 0, pressed, exits, "Off");
    };
    assert(!update(-1) && exits == 0);
    assert(update(0, 0) && !update(0)); // Suppress stale input on entry.
    assert(registry.get<Counter>().clicks == 0);
    assert(update(0, 0));
    registry.render(0, drawn, 0);
    assert(drawn == 1);
    assert(update(1, 0) && exits == 1);
    registry.render(1, drawn, 0);
    assert(drawn == 0);
    assert(update(1, 0) && update(1, 1));
    assert(update(-1) && !update(-1) && exits == 2);
    assert(update(0) && registry.get<Counter>().clicks == 1);
}
