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
    float horizontal = 0, vertical = 0;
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
        const Action action = navigation.update(now, input, toolbox.keepAwake(), displayReady);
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
        const bool restored = !displayReady_ && displayReady;
        displayReady_ = displayReady;

        if (changed && previous == Screen::Level) level.exit();
        if (!displayReady && screen == Screen::Level) level.unavailable();
        if (!displayReady && screen == Screen::Companion) {
            companion.gyroLost();
            companion.accelLost();
        }
        if (changed && previous == Screen::Remote) remote.reset();
        if (exiting) {
            companion.leave();
            if (waking) companion.clearPending();
        }
        devices.dailyMotion = {};
        if (running_ && displayReady && navigation.awake() && !exiting && toolbox.dailyMotionActive())
            devices.dailyMotion = dailySample(motion);
        bool redraw = navigation.awake() &&
                      battery.update(now, regs, waking || (changed && screen == Screen::Battery));
        toolbox.native.get<LoRaWanApp>().setBattery(battery.percent());
        if (toolbox.update(now, navigation, action, battery.display(), devices, displayReady))
            redraw = true;
        companion.setSound(navigation.settings().sound);
        if (toolbox.themes.installed()) companion.event(now, LifeEvent::Theme);
        auto& native = toolbox.native;
        if (auto event = native.get<FocusApp>().takeEvent()) companion.event(now, *event);
        if (auto event = native.get<GamesApp>().takeEvent()) companion.event(now, *event);

        const bool visiting = screen == Screen::Companion;
        if (updateMotion(now, motion, devices.hid, displayReady, exiting)) redraw = true;
        if (!navigation.awake()) return false;
        if (screen == Screen::Launcher && (entering || now - clockAt_ >= 1000)) {
            const int time = devices.system.utcMinutes();
            if (navigation.launcherUtc != time) redraw = true;
            navigation.launcherUtc = time;
            clockAt_ = now;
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
        return redraw || restored || changed || waking || action != Action::None ||
               focus != navigation.focus();
    }

private:
    // A pending conversion ages out in the app. A failed conversion is
    // invalid immediately, so no previously armed motion can carry over.
    template<class Motion>
    static DailyMotionSample dailySample(Motion& motion) {
        DailyMotionSample sample;
        const auto result = motion.read(sample.x, sample.y, sample.z);
        if (result == Sample::Pending) return {};
        if (result == Sample::Error) return {true, 0, 0, 0};
        sample.fresh = true;
        return sample;
    }

    template<class Motion, class Hid>
    bool updateMotion(uint32_t now, Motion& motion, Hid& hid, bool displayReady, bool exiting) {
        auto& mouse = toolbox.native.get<AirMouseApp>();
        const auto screen = navigation.screen();
        const bool wantsGyro = screen == Screen::Companion || mouse.pointing();
        const bool wantsMotion = displayReady && navigation.awake() &&
                                 (wantsGyro || screen == Screen::Level || toolbox.dailyMotionActive());
        if (exiting || !wantsMotion) {
            gyroReady_ = false;
            if (running_) stopping_ = true;
            running_ = attempted_ = false;
        }
        // Retry failed shutdowns even while blank. Never start the next
        // sensor until the previous stop succeeds.
        if (stopping_) stopping_ = !motion.stop();
        if (wantsMotion && !attempted_ && !stopping_) {
            attempted_ = true;
            running_ = wantsGyro ? motion.startGyro() : motion.start();
            if (!running_) stopping_ = !motion.stop();
        }
        if (!mouse.pointing()) return false;
        const auto reading = running_ ? motion.readMotion() : MotionReading{};
        if (!running_ || reading.gyro == Sample::Error)
            mouse.unavailable(hid);
        else if (reading.gyro != Sample::Fresh ||
                 !mouse.point(now, reading.horizontal, reading.vertical, hid))
            return false;

        // A sensor or report failure can end the session after native.update.
        if (running_) stopping_ = !motion.stop();
        running_ = attempted_ = false;
        navigation.cancelActivation();
        return true;
    }

    uint32_t lastSample_ = 0;
    uint32_t clockAt_ = 0;
    bool gyroReady_ = false;
    bool first_ = true;
    bool displayReady_ = false;
    bool attempted_ = false;
    bool running_ = false;
    bool stopping_ = false;
};

} // namespace wolfy
