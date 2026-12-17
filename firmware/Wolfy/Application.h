#pragma once

#include <cstring>
#include "Battery.h"
#include "Level.h"
#include "Navigation.h"
#include "Remote.h"

namespace wolfy {

enum class Sample { Pending, Fresh, Error };

class Application {
public:
    Navigation navigation;
    Battery battery;
    Level level;
    Remote remote;

    // Return true when the visible screen needs repainting.
    template<class Regs, class Motion, class Sender>
    bool update(uint32_t now, Input input, Regs& regs, Motion& motion, Sender& sender) {
        const auto previous = navigation.screen();
        const int focus = navigation.focus();
        const bool waking = !navigation.awake();
        const Action action = navigation.update(now, input);
        const auto screen = navigation.screen();
        const bool changed = previous != screen;
        if (changed && previous == Screen::Level) {
            motion.stop();
            level.exit();
        }
        if (changed && previous == Screen::Remote) remote.reset();
        if (!navigation.awake()) return false;

        bool redraw = battery.update(now, regs, waking || (changed && screen == Screen::Battery));
        if (screen == Screen::Level) {
            if (changed) running_ = motion.start();
            if (running_) {
                float x, y, z;
                const auto sample = motion.read(x, y, z);
                if (level.status() != LevelStatus::Unavailable &&
                    (sample == Sample::Error || now - lastSample_ >= 100)) {
                    // More than two missing 25 Hz periods invalidate Zero.
                    level.unavailable();
                    redraw = true;
                }
                if (sample == Sample::Fresh) {
                    level.update(x, y, z);
                    lastSample_ = now;
                    redraw = true;
                }
            }
            if (action == Action::Zero) level.zero();
            if (action == Action::Reset) level.reset();
        }
        if (screen == Screen::Remote) {
            const auto before = remote.status();
            remote.update(now, action, sender);
            if (std::strcmp(before, remote.status()) != 0) redraw = true;
        }
        return redraw || changed || waking || action != Action::None || focus != navigation.focus();
    }

private:
    uint32_t lastSample_ = 0;
    bool running_ = false;
};

} // namespace wolfy
