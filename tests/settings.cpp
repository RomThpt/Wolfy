#include <cassert>
#include "Navigation.h"

using namespace wolfy;

struct Storage {
    bool present = false, writable = true, accessible = true;
    int writes = 0;
    Settings data;
    bool begin(const char*, bool) { return accessible; }
    void end() {}
    bool isKey(const char*) const { return present; }
    bool getBool(const char*, bool) const { return true; }
    size_t getBytes(const char*, void* value, size_t length) const {
        assert(length == sizeof data);
        std::memcpy(value, &data, length);
        return length;
    }
    size_t putBytes(const char*, const void* value, size_t length) {
        ++writes;
        if (!writable) return 0;
        present = true;
        std::memcpy(&data, value, length);
        return length;
    }
};

static void storage() {
    constexpr int count = Navigation::toolCount;
    Storage prefs;
    SettingsStore store;
    auto value = store.load(prefs, count);
    assert(value.sound && value.volume == 3 && !prefs.writes);
    value.volume = 1;
    value.dim = value.saver = 1;
    value.favorites[0] = 0;
    std::swap(value.order[0], value.order[4]);
    assert(store.save(prefs, value, count));
    assert(store.save(prefs, value, count) && prefs.writes == 1);
    SettingsStore restart;
    const auto copy = restart.load(prefs, count);
    assert(!std::memcmp(&copy, &value, sizeof value));
    assert(copy.valid(Settings::capacity));
    value.volume = 3;
    prefs.writable = false;
    assert(!restart.save(prefs, value, count) && prefs.data.volume == 1);
    prefs.writable = true;
    prefs.data.version = 2;
    assert(!restart.save(prefs, value, count));
    SettingsStore newer;
    assert(!newer.load(prefs, count).sound && newer.protectedRecord());
    assert(!newer.save(prefs, value, count) && prefs.writes == 2);
    prefs.accessible = false;
    SettingsStore unread;
    assert(!unread.load(prefs, count).sound);
    prefs.accessible = true;
    assert(!unread.save(prefs, value, count));
    Navigation nav;
    for (int i = 0; i < int(sizeof value); ++i) {
        Settings corrupt;
        reinterpret_cast<unsigned char*>(&corrupt)[i] = 255;
        assert(!nav.applySettings(corrupt));
    }
    value.favorites[0] = value.favorites[2];
    assert(!nav.applySettings(value));
    value.favorites[0] = 0;
    value.order[1] = value.order[2];
    assert(!nav.applySettings(value));
    assert(nav.settings().tool(4) == 4);
}

static void keys() {
    Navigation nav;
    uint32_t now = 0;
    auto key = [&](int number, uint32_t duration = 50) {
        nav.update(++now, {number == 1, number == 2});
        return nav.update(now += duration, {});
    };
    key(1, 700);
    for (int i = 0; i < 4; ++i) key(1);
    key(2);
    assert(nav.screen() == Screen::Setup);
    for (int i = 1; i <= 3; ++i) {
        key(2);
        assert(nav.settings().sound && nav.settings().volume == i);
    }
    key(2);
    assert(!nav.settings().sound);
    key(1);
    key(2);
    assert(nav.settings().dim);
    for (int i = 0; i < 4; ++i) key(1);
    key(2);
    assert(nav.screen() == Screen::Sleep && nav.focus() == 0);
    key(2);
    assert(nav.screen() == Screen::Setup);
    for (int i = 0; i < 5; ++i) key(1);
    key(2);
    key(1);
    assert(key(2, 700) == Action::None && nav.screen() == Screen::Launcher);
}

int main() {
    storage();
    keys();
}
