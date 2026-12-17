#pragma once

#include <cstring>
#include "Battery.h"
#include "Companion.h"
#include "Level.h"
#include "Navigation.h"
#include "Remote.h"
#include "Toolbox.h"

namespace wolfy {

enum class Sample { Pending, Fresh, Error };

struct MotionReading {
    Sample gyro = Sample::Pending;
    Sample accel = Sample::Pending;
    float speed = 0, x = 0, y = 0, z = 0;
};

class Application {
public:
    Navigation navigation;
    Battery battery;
    Level level;
    Remote remote;
    Companion companion;
    Toolbox toolbox;

    bool sleepRequested = false;
    bool gyroReady() const { return gyroReady_; }

    // Return true when the visible screen needs repainting.
    template<class Regs, class Motion, class Sender, class Devices>
    bool update(uint32_t now, Input input, Regs& regs, Motion& motion, Sender& sender,
                Devices& devices, bool displayReady) {
        const auto previous = navigation.screen();
        const int focus = navigation.focus();
        const bool wasMore = navigation.more();
        const bool wasAwake = navigation.awake();
        // Leave a full idle interval to read the result after a transfer.
        const bool busy = stopping_ || toolbox.stopping();
        const Action action = navigation.update(now, input, toolbox.themes.active(), displayReady);
        companion.setSound(navigation.settings().sound);
        sleepRequested = false;
        if (displayReady && action == Action::ReadClock) {
            const int utc = devices.system.utcMinutes();
            navigation.utc = utc < 0 || utc >= 1440 ? 0 : utc;
        } else if (displayReady && action == Action::SetClock) {
            navigation.message = devices.system.setUtcMinutes(navigation.utc) ? "UTC set" : "Set failed";
        } else if (displayReady && action == Action::Sleep) {
            if (busy) navigation.message = "Busy - retry";
            else if (companion.life().dirty()) navigation.message = "Save pending";
            else sleepRequested = true;
        }
        const auto screen = navigation.screen();
        const bool changed = previous != screen || wasMore != navigation.more();
        const bool waking = navigation.woke();
        const bool exiting = changed || (wasAwake && !navigation.awake()) || waking;
        const bool entering = first_ || changed || waking;
        first_ = false;

        if (changed && previous == Screen::Level) level.exit();
        if (changed && previous == Screen::Remote) remote.reset();
        if (exiting) {
            companion.leave();
            if (waking) companion.clearPending();
            gyroReady_ = false;
            stopping_ = stopping_ || running_;
            starting_ = running_ = false;
        }
        // A failed disable may have left either sensor active. Retry even
        // while blank, and wait for confirmation before starting the other.
        if (stopping_) stopping_ = !motion.stop();
        bool redraw = navigation.awake() &&
                      battery.update(now, regs, waking || (changed && screen == Screen::Battery));
        if (toolbox.update(now, navigation, action, battery.display(), devices, displayReady))
            redraw = true;
        if (toolbox.themes.installed()) companion.event(now, LifeEvent::Theme);
        if (!navigation.awake()) return false;
        if (screen == Screen::Launcher && (entering || now - clockAt_ >= 1000)) {
            const int time = devices.system.utcMinutes();
            if (navigation.launcherUtc != time) redraw = true;
            navigation.launcherUtc = time;
            clockAt_ = now;
        }
        const bool visiting = screen == Screen::Companion;
        if (entering && (screen == Screen::Level || visiting)) starting_ = true;
        if (starting_ && !stopping_) {
            starting_ = false;
            running_ = visiting ? motion.startGyro() : motion.start();
            if (!running_) stopping_ = !motion.stop();
        }

        if ((screen == Screen::Launcher && !navigation.more()) || visiting) {
            if (entering) companion.enter(now, waking);
            const auto pose = companion.pose();
            const auto frame = companion.frame();
            companion.update(now, battery.percent(), battery.charging());
            if (action == Action::Pet) companion.pet(now);
            if (action == Action::Howl) companion.howl(now);
            if (visiting && running_) {
                const auto data = motion.readMotion();
                const auto sample = data.gyro;
                if (data.accel == Sample::Error) companion.accelLost();
                if (action == Action::None && data.accel == Sample::Fresh)
                    companion.acceleration(now, data.x, data.y, data.z);
                const bool ready = gyroReady_;
                if (sample == Sample::Error || now - lastSample_ >= 60) {
                    companion.gyroLost();
                    gyroReady_ = false;
                }
                if (sample == Sample::Fresh) {
                    gyroReady_ = true;
                    if (action == Action::None) companion.twist(now, data.speed);
                    lastSample_ = now;
                }
                if (ready != gyroReady_) redraw = true;
            }
            if (pose != companion.pose() || frame != companion.frame()) redraw = true;
        }
        if (screen == Screen::Level) {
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
            if (action == Action::Zero && level.zero()) companion.event(now, LifeEvent::Tool);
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
    uint32_t clockAt_ = 0;
    bool gyroReady_ = false;
    bool first_ = true;
    bool starting_ = false;
    bool running_ = false;
    bool stopping_ = false;
};

} // namespace wolfy
