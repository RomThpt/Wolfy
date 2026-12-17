#pragma once

#include "Ports.h"
#include "ToolboxView.h"

namespace wolfy::ui {

template<class Canvas>
void ports(Canvas& canvas, int focus, const Ports& values) {
    char telemetry[18];
    std::snprintf(telemetry, sizeof(telemetry), "%s  %s mA", values.usb(), values.current());
    const char* names[] = {"Qwiic", "Grove", "HAT D2/D3", "USB stream"};
    const char* details[] = {values.qwiic(), values.grove(), values.hat(), telemetry};
    for (int i = 0; i < 4; ++i) {
        const Rect r = layout::remote[i];
        tile(canvas, r, i == focus);
        label(canvas, {r.x, r.y + 4, r.w, 20}, names[i], 1.5f);
        label(canvas, {r.x, r.y + 24, r.w, 16}, details[i], 1, i == focus ? amber : white);
    }
}

} // namespace wolfy::ui
