#pragma once

#include <cstring>
#include <stdint.h>

namespace wolfy {

// IDs follow registration order. Reserve future IDs so appending an app
// keeps the same on-flash format. The mascot and first page stay fixed.
struct Settings {
    static constexpr int capacity = 36;
    uint8_t version = 1;
    uint8_t sound = 0, volume = 3, dim = 0, saver = 0;
    uint8_t favorites[4]{2, 6, 7, 8};
    uint8_t order[capacity - 4]{};

    constexpr Settings() {
        for (int i = 4; i < capacity; ++i) order[i - 4] = i;
    }

    bool valid(int count) const {
        if (version != 1 || sound > 1 || volume < 1 || volume > 3 || dim > 1 || saver > 1 ||
            count < 4 || count > capacity) return false;
        bool seen[capacity]{};
        for (auto id : favorites) {
            if (id >= count || seen[id]) return false;
            seen[id] = true;
        }
        bool ordered[capacity]{};
        for (int i = 4; i < capacity; ++i) {
            const auto id = order[i - 4];
            if (id < 4 || id >= capacity || ordered[id] || (i >= count && id != i)) return false;
            ordered[id] = true;
        }
        return true;
    }

    int tool(int slot) const { return slot < 4 ? slot : order[slot - 4]; }
    int position(int id) const {
        for (int i = 0; i < capacity; ++i) if (tool(i) == id) return i;
        return -1;
    }
};
static_assert(sizeof(Settings) == 41);

class SettingsStore {
public:
    template<class Preferences>
    Settings load(Preferences& prefs, int count) {
        Settings value;
        if (!prefs.begin("wolfy", true)) return value;
        present_ = prefs.isKey(key);
        if (!present_) value.sound = prefs.getBool("sound", false);
        else if (!read(prefs, value) || !value.valid(count)) {
            protected_ = true;
            value = {};
        }
        prefs.end();
        saved_ = value;
        return value;
    }

    bool protectedRecord() const { return protected_; }

    template<class Preferences>
    bool save(Preferences& prefs, const Settings& value, int count) {
        if (protected_ || !value.valid(count) || !prefs.begin("wolfy", false)) return false;
        Settings current;
        const bool present = prefs.isKey(key);
        const bool readable = present && read(prefs, current);
        bool ok = readable && !std::memcmp(&current, &value, sizeof value);
        // Never overwrite an unread or externally changed record.
        if (!ok && present == present_ &&
            (!present || (readable && !std::memcmp(&current, &saved_, sizeof saved_)))) {
            ok = prefs.putBytes(key, &value, sizeof value) == sizeof value;
        }
        prefs.end();
        if (ok) {
            saved_ = value;
            present_ = true;
        }
        return ok;
    }

private:
    template<class Preferences>
    static bool read(Preferences& prefs, Settings& value) {
        return prefs.getBytes(key, &value, sizeof value) == sizeof value;
    }

    static constexpr auto key = "controls1";
    Settings saved_;
    bool present_ = false, protected_ = false;
};

} // namespace wolfy
