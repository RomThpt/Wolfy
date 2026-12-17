#pragma once

#include <stdint.h>

namespace wolfy {

// Send one event per completed outcome. Opening a tool, cancelling and
// polling an unchanged result are never events.
enum class LifeEvent { Pet, Howl, Twist, Shake, Flip, Tool, Focus, Win, Theme, Miss };
enum class Mood { Calm, Happy, Playful, Proud, Shy };

class Life {
public:
    uint16_t xp() const { return xp_; }
    int level() const { return 1 + xp_ / 25; }
    Mood mood() const { return mood_; }
    uint16_t badges() const { return badges_; }
    bool dirty() const { return dirty_; }
    bool failed() const { return failed_; }

    // One badge for the first success of each kind. Crossing a century
    // of XP triggers a special animation after the normal reaction.
    bool record(uint32_t now, LifeEvent event) {
        if (event < LifeEvent::Pet || event > LifeEvent::Miss) return false;
        const auto before = packed();
        const int century = xp_ / 100;
        if (event == LifeEvent::Miss) {
            mood_ = Mood::Shy;
        } else {
            const bool play = event <= LifeEvent::Flip;
            mood_ = event <= LifeEvent::Howl ? Mood::Happy : play ? Mood::Playful : Mood::Proud;
            badges_ |= 1u << int(event);
            const int next = xp_ + (play ? 1 : 5);
            xp_ = next > limit ? limit : next;
        }
        if (before != packed() && !dirty_) {
            dirty_ = true;
            changedAt_ = now;
        }
        return xp_ / 100 != century;
    }

    // Read once at startup. A missing namespace is normal on a fresh board.
    template<class Preferences>
    void load(Preferences& prefs) {
        *this = Life{};
        if (!prefs.begin("wolfy", true)) return;
        if (prefs.isKey(key)) {
            const auto value = prefs.getUInt(key, UINT32_MAX);
            const auto xp = value & 0xfff;
            const auto mood = (value >> 12) & 7;
            if ((value >> 24) == version && xp <= limit && mood <= int(Mood::Shy)) {
                xp_ = xp;
                mood_ = Mood(mood);
                badges_ = (value >> 15) & 0x1ff;
                saved_ = value;
            } else {
                failed_ = true;
            }
        }
        prefs.end();
    }

    // Poll even while blank. Coalesce bursts for five seconds and throttle
    // retries just like successful writes. Never replace an unread record.
    template<class Preferences>
    void save(uint32_t now, Preferences& prefs) {
        if (!dirty_ || now - changedAt_ < 5000 ||
            (attempted_ && now - lastAttempt_ < 60000)) return;
        attempted_ = true;
        lastAttempt_ = now;
        failed_ = true;
        if (!prefs.begin("wolfy", false)) return;
        const auto value = packed();
        const bool present = prefs.isKey(key);
        const auto current = present ? prefs.getUInt(key, UINT32_MAX) : 0;
        if (current == saved_ && present == (saved_ != 0) &&
            (current == value || prefs.putUInt(key, value) == sizeof(value))) {
            saved_ = value;
            failed_ = dirty_ = false;
        }
        prefs.end();
    }

private:
    // The NVS integer holds XP (12 bits), mood (3), badges (9) and version (8).
    uint32_t packed() const {
        return version << 24 | uint32_t(badges_) << 15 | uint32_t(mood_) << 12 | xp_;
    }

    static constexpr auto key = "life1";
    static constexpr uint32_t version = 1;
    static constexpr int limit = 2474; // Level 99
    uint16_t xp_ = 0;
    uint16_t badges_ = 0;
    Mood mood_ = Mood::Calm;
    uint32_t saved_ = 0;
    uint32_t changedAt_ = 0;
    uint32_t lastAttempt_ = 0;
    bool attempted_ = false;
    bool dirty_ = false;
    bool failed_ = false;
};

} // namespace wolfy
