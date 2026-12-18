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
adds the launcher tile, touch targets, key sequence and title. V1 theme
icons belong to the eight original tools. New tiles use the theme's text
and palette.

Keep registration order stable. The eight original tools occupy IDs 0–7.
System has ID 8, followed by Focus, Motion, Games, Scope, Sensors, Air
Mouse, Media, Walkie, Library, Update, Music, FSK, Home and LoRaWAN (ID 22). The 41-byte
[settings record](../firmware/Wolfy/Settings.h) reserves space for 36 tools
including the original eight. User order changes positions, never IDs.
Appending preserves existing records and [USB backups](../docs/library.md).
Removing or reordering registered types requires a migration. Mirror the
default order and control rectangles in the
[Studio preview](../tools/theme/preview.js) and its tests.

## Lifecycle

- Use a short printable ASCII title (1–14 characters). Omit the rectangle
  array for read-only apps. Otherwise choose `layout::level` for two
  controls, `layout::themes` for three, `layout::remote` for four, or provide
  a static constexpr array of non-overlapping rectangles below the 32-pixel
  header. Array order defines KEY1 traversal.
- The shell calls `update(now, pressed, devices, radioStatus)` on each visible
  poll. The first call and idle polls pass -1. A completed action supplies
  a zero-based control index once. Return true to redraw. Subtract unsigned
  millisecond timestamps for wrap-safe intervals. Keep constructors idle.
- `radioStatus` is a static label (Off, Stopping, Wi-Fi, BLE, LoRa, FSK, LoRaWAN or
  802.15.4). The shell suppresses activation through shutdown retries.
  New radio users need arbitration and off-screen teardown in
  [Toolbox](../firmware/Wolfy/Toolbox.h) before enabling hardware.
- `leave(devices)` runs once on exit, blanking or display loss. Release
  resources and reset transient state. A wake gesture starts no action.
- Keep `render` const and side-effect free apart from drawing. It receives
  either the frame sprite or the display. The shell draws Back, title and
  battery status. Use theme colors and draw the selected control outline.

## Shared resources and changing controls

Registration alone never starts a driver. The following hooks are explicit
in [Toolbox](../firmware/Wolfy/Toolbox.h) and
[Application](../firmware/Wolfy/Application.h).

- When a change can turn a held control into another action, include the
  relevant state in `controlState()`. For example, entering Library review
  must discard a held Confirm. Also reject an action that arrives on the
  same poll as an asynchronous transition. Check deadlines before acting.
- Most sessions end on the normal idle timeout. Add an exception to
  `keepAwake()` only during an operation that needs it, such as a running
  timer. Still handle Back and display loss.
- Air Mouse and Media share one BLE adapter. Include ownership in
  `radioStatus()`, unfinished shutdown in `stopping()` and poll retries
  before dispatch every loop. This also blocks deep sleep during teardown.
- Use the existing motion adapter for the shared IMU. Motion and Games
  consume one fresh conversion per poll via `devices.dailyMotion` in g.
  A pending sample carries no previous data. Reject invalid readings and
  expire old data after 100 ms. Air Mouse gets fresh gyro data only after
  Enable. Leave the shared I²C bus running when releasing the sensor.
- Focus and Games return a [companion event](../docs/life.md) once per
  completed outcome through `takeEvent()`. Keep rendering free of rewards.

## Verification

Add hardware adapters to `Devices` in the sketch and a corresponding fake
to `Fixture` in [the application tests](../tests/app.cpp). Exercise entry,
cancellation, wake, unavailable readings, teardown and both input paths.
Run [host checks and a board compile](../README.md#host-checks).
