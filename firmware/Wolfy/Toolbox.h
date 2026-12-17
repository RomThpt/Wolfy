#pragma once

#include "Navigation.h"
#include "Nearby.h"
#include "Ports.h"
#include "Radios.h"

namespace wolfy {

class Toolbox {
public:
    Ports ports;
    Nearby nearby;
    Radios radios;

    bool stopping() const { return nearby.stopping() || radios.stopping(); }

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

        // Always poll both shutdown paths, even while blank. Discard actions
        // during retries, including the poll that confirms the radio is free.
        const bool retry = stopping();
        const auto previousShare = nearby.mode();
        const auto previousRadio = radios.mode();
        const bool sharing = active && nav.screen() == Screen::Nearby;
        const bool listening = active && nav.screen() == Screen::Radios;
        const bool shareChange = nearby.update(now, sharing, retry ? -1 : pressed,
                                               battery, devices.nearby);
        const bool radioChange = radios.update(now, listening, retry ? -1 : pressed, devices.radios);
        const bool changedMode = previousShare != nearby.mode() || previousRadio != radios.mode();
        const bool blocked = (sharing || listening) && (retry || stopping() || changedMode);
        if (!displayReady || blocked) nav.cancelActivation();
        return portChange || (retry ? !stopping() : shareChange || radioChange);
    }

private:
    bool portsOpen_ = false;
};

} // namespace wolfy
