# Native apps

Wolfy builds trusted C++17 apps into the sketch. Each app has one instance
for the lifetime of the firmware. [System](../firmware/Wolfy/SystemApp.h)
shows how to sample a device, format unavailable readings and refresh a view
without blocking the main loop. [The registry test](../tests/sdk.cpp)
exercises two apps, control activation and teardown.

## Add a tool

Save this example as `Counter.h` next to `NativeApps.h`.

```cpp
#pragma once
#include <cstdio>
#include "AppSDK.h"
#include "ToolboxView.h"

namespace wolfy {

struct Counter {
    static constexpr AppDescriptor descriptor{"Counter", layout::level};
    unsigned value = 0;

    template<class Devices>
    bool update(uint32_t, int pressed, Devices&, const char*) {
        if (pressed < 0) return false;
        value = pressed == 0 ? (value + 1) % 10000 : 0;
        return true;
    }

    template<class Devices>
    void leave(Devices&) { value = 0; }

    template<class Canvas>
    void render(Canvas& c, int focus) const {
        char text[12];
        std::snprintf(text, sizeof text, "%u", value);
        ui::label(c, {4, 35, 162, 96}, text, 3);
        for (int i = 0; i < 2; ++i) {
            ui::tile(c, layout::level[i], i == focus);
            ui::label(c, layout::level[i], i ? "Clear" : "Add", 1.5f);
        }
    }
};

} // namespace wolfy
```

Include the header in [NativeApps.h](../firmware/Wolfy/NativeApps.h) and
append `Counter` to the type list in `NativeRegistry<...>`. Registration
adds the launcher tile, touch targets, key sequence and title. Keep System
first for its control center shortcut. V1 theme icons belong to the eight
original tools. New tiles use the theme's text and palette.

## Lifecycle

- Use a short printable ASCII title (1–10 characters). Omit the rectangle
  array for read-only apps. Otherwise choose `layout::level` for two
  controls, `layout::themes` for three, `layout::remote` for four, or provide
  a static constexpr array of non-overlapping rectangles below the 32-pixel
  header. Array order defines KEY1 traversal.
- The shell calls `update(now, pressed, devices, radioStatus)` on each visible
  poll. The first call and idle polls pass -1. A completed action supplies
  a zero-based control index once. Return true to redraw. Subtract unsigned
  millisecond timestamps for wrap-safe intervals. Keep constructors idle.
- `radioStatus` is a static label (Off, Stopping, Wi-Fi, BLE, LoRa or
  802.15.4). The shell suppresses activation through shutdown retries.
  New radio users need arbitration and off-screen teardown in
  [Toolbox](../firmware/Wolfy/Toolbox.h) before enabling hardware.
- `leave(devices)` runs once on exit, blanking or display loss. Release
  resources and reset transient state. A wake gesture starts no action.
- Keep `render` const and side-effect free apart from drawing. It receives
  either the frame sprite or the display. The shell draws Back, title and
  battery status. Use theme colors and draw the selected control outline.

Add hardware adapters to `Devices` in the sketch and a corresponding fake
to `Fixture` in [the application tests](../tests/app.cpp). Exercise entry,
cancellation, wake, unavailable readings, teardown and both input paths.
Run [host checks and a board compile](../README.md#host-checks).
