#pragma once

#include "Navigation.h"
#include "Nearby.h"
#include "Ports.h"
#include "Radios.h"
#include "ThemeInstall.h"

namespace wolfy {

class Toolbox {
public:
    Ports ports;
    Nearby nearby;
    Radios radios;
    ThemeInstall themes;
    NativeApps native;

    const char* radioStatus() const {
        if (stopping()) return "Stopping";
        if (nearby.mode() == NearbyMode::Wifi || themes.mode() == ThemeMode::Wifi) return "Wi-Fi";
        if (nearby.mode() == NearbyMode::Ble) return "BLE";
        if (radios.mode() == RadioMode::LoRa) return "LoRa";
        if (radios.mode() == RadioMode::Ieee) return "802.15.4";
        return "Off";
    }

    bool stopping() const { return nearby.stopping() || radios.stopping() || themes.stopping(); }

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
        if (nav.woke()) native.update(-1, now, -1, devices, radioStatus());
        const int index = displayReady && nav.awake() ? nav.nativeIndex() : -1;
        const bool appChange = native.update(index, now, blocked ? -1 : pressed, devices, radioStatus());
        return appChange || portChange || (retry ? !stopping() : shareChange || radioChange || themeChange);
    }

private:
    bool portsOpen_ = false;
};

} // namespace wolfy
