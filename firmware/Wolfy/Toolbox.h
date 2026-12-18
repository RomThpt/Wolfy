#pragma once

#include "Navigation.h"
#include "Nearby.h"
#include "Ports.h"
#include "Radios.h"
#include "ThemeInstall.h"

namespace wolfy {

class Toolbox {
    // A held control can change meaning while waiting for release, e.g.
    // Pair -> Stop, Enable -> Left or Start USB -> Cancel.
    auto controlState() const {
        const auto& mouse = native.get<AirMouseApp>();
        const auto& media = native.get<MediaApp>();
        const auto& library = native.get<LibraryApp>();
        return std::make_tuple(mouse.active(), mouse.ready(), mouse.pointing(),
                               media.active(), media.ready(), native.get<FocusApp>().active(),
                               native.get<GamesApp>().active(), native.get<WalkieApp>().active(),
                               library.active(), library.reviewing(), native.get<UpdateApp>().state(),
                               native.get<MusicApp>().active(), native.get<FskApp>().active(),
                               native.get<FskApp>().antenna(), native.get<HomeApp>().active(),
                               native.get<HomeApp>().ready(), native.get<LoRaWanApp>().state(),
                               native.get<ChatApp>().active(), native.get<ChatApp>().antenna(),
                               native.get<MeshApp>().role(), native.get<MeshApp>().active(),
                               native.get<PairApp>().mode(),
                               native.get<MeshtasticApp>().active(), native.get<MeshtasticApp>().sending());
    }

public:
    Ports ports;
    Nearby nearby;
    Radios radios;
    ThemeInstall themes;
    NativeApps native;

    uint16_t toneHz(uint32_t now) {
        if (nearby.finding()) return nearby.toneHz(now);
        const auto& music = native.get<MusicApp>();
        return music.active() ? music.toneHz(now) : radios.toneHz(now);
    }

    bool dailyMotionActive() const {
        return native.get<MotionApp>().active() || native.get<GamesApp>().active();
    }

    bool keepAwake() const {
        return themes.active() || dailyMotionActive() || native.get<FocusApp>().active() ||
               native.get<UpdateApp>().active() || native.get<PairApp>().usbActive();
    }

    const char* radioStatus() const {
        if (stopping()) return "Stopping";
        if (nearby.mode() == NearbyMode::Wifi || themes.mode() == ThemeMode::Wifi) return "Wi-Fi";
        if (nearby.mode() == NearbyMode::Ble || nearby.mode() == NearbyMode::Beacon ||
            native.get<AirMouseApp>().active() || native.get<MediaApp>().active()) return "BLE";
        if (radios.mode() == RadioMode::LoRa) return "LoRa";
        if (radios.mode() == RadioMode::Ieee) return "802.15.4";
        if (native.get<FskApp>().active()) return "FSK";
        if (native.get<LoRaWanApp>().active()) return "LoRaWAN";
        if (native.get<ChatApp>().live()) return "Chat";
        if (native.get<MeshApp>().live()) return "Mesh";
        if (native.get<MeshtasticApp>().active()) return "Meshtastic";
        return "Off";
    }

    bool stopping() const {
        return nearby.stopping() || radios.stopping() || themes.stopping() ||
               native.get<AirMouseApp>().stopping() || native.get<MediaApp>().stopping() ||
               native.get<FskApp>().stopping() || native.get<LoRaWanApp>().stopping() ||
               native.get<ChatApp>().stopping() || native.get<MeshApp>().stopping() ||
               native.get<MeshtasticApp>().stopping();
    }

    template<class Devices>
    bool update(uint32_t now, Navigation& nav, Action action,
                const BatteryDisplay& battery, Devices& devices, bool displayReady) {
        // A gesture at the idle deadline may blank and wake in the same poll.
        const bool active = displayReady && nav.awake() && !nav.woke();
        const int pressed = action == Action::Activate ? nav.focus() : -1;
        const bool inPorts = active && nav.screen() == Screen::Ports;
        if (portsOpen_ && !inPorts) ports.exit();
        portsOpen_ = inPorts;
        const bool portChange = inPorts && ports.update(now, pressed, devices.ports);

        // Always poll all shutdown paths, even while blank. Discard actions
        // during retries, including the poll that confirms the radio is free.
        const bool retry = stopping();
        native.get<AirMouseApp>().retry(devices.hid);
        native.get<MediaApp>().retry(devices.hid);
        native.get<FskApp>().retry(devices.fsk);
        native.get<LoRaWanApp>().retry(devices.wan);
        native.get<ChatApp>().retry(devices.chat);
        native.get<MeshApp>().retry(devices.mesh);
        native.get<MeshtasticApp>().retry(devices.meshtastic);
        const auto previousShare = nearby.mode();
        const auto previousRadio = radios.mode();
        const auto previousTheme = themes.mode();
        const bool sharing = active && nav.screen() == Screen::Nearby;
        const bool listening = active && nav.screen() == Screen::Radios;
        const bool installing = active && nav.screen() == Screen::Themes;
        const int request = retry ? -1 : pressed;
        const bool shareChange = nearby.update(now, sharing, request, battery, devices.nearby);
        const bool radioChange = radios.update(now, listening, request, devices.radios);
        const bool themeChange = themes.update(now, installing, request, devices.themes);
        const bool changedMode = previousShare != nearby.mode() || previousRadio != radios.mode() ||
                                 previousTheme != themes.mode();
        const bool blocked = (sharing || listening || installing || nav.nativeIndex() >= 0) &&
                             (retry || stopping() || changedMode);
        if (!displayReady || blocked) nav.cancelActivation();
        const auto before = controlState();
        native.get<MusicApp>().setVolume(nav.settings().sound ? nav.settings().volume : 0);
        if (nav.woke()) native.update(-1, now, -1, devices, radioStatus());
        const auto& walkie = native.get<WalkieApp>();
        bool redirected = false;
        if (active && !blocked && nav.nativeIndex() == NativeApps::indexOf<WalkieApp>() &&
            !walkie.active() && pressed >= 0 && pressed < WalkieApp::demoControl) {
            static constexpr int shortcuts[]{NativeApps::indexOf<MeshtasticApp>(), NativeApps::indexOf<ChatApp>(),
                                             NativeApps::indexOf<RadioSettingsApp>()};
            redirected = nav.openNativeShortcut(shortcuts[pressed]);
        }
        const int index = displayReady && nav.awake() ? nav.nativeIndex() : -1;
        const bool appChange = native.update(index, now, blocked || redirected ? -1 : pressed, devices, radioStatus());
        nav.setWalkieDemo(walkie.active());
        if (before != controlState()) {
            nav.cancelActivation();
            return true;
        }
        return appChange || portChange || (retry ? !stopping() : shareChange || radioChange || themeChange);
    }

private:
    bool portsOpen_ = false;
};

} // namespace wolfy
