# Air Mouse and Media

These native apps implement [issue #40](https://github.com/RomThpt/Wolfy/issues/40).
Registration, radio arbitration and physical gyro samples belong to
[the integration step](https://github.com/RomThpt/Wolfy/issues/44).

1. Open a tool, then choose **Pair**. On your computer, select **Wolfy HID**
   in Bluetooth settings. Enter the six digits displayed on Wolfy if prompted.
   Use only a computer you own or have permission to control.
2. Wait for **Paired**. The four hexadecimal digits are the last two bytes of
   the peer identity address, a recognition aid for returning computers. If
   another computer connected, choose **Stop**. Pairing sends no input.
3. Choose **Enable**. In Air Mouse, rotate the board to move the pointer
   and use **Left** or **Right** for a click. In Media, use **Play/Pause**,
   **Vol -** or **Vol +**. Each button sends one press and release.
4. Choose **Stop** or leave the tool to end the connection. Blanking,
   disconnect, loss of subscription, host suspend and the two-minute
   deadline also end the session. Reopening or waking requires another
   Pair and Enable. A computer may remember the existing bond.

## Integration and checks

Include `HidApp.h`, register `AirMouseApp` and `MediaApp`, and provide one
shared `HidDevice` as `devices.hid`. Block other radios while either app
is active or stopping. Poll both `retry(devices.hid)` calls even while
blank and suppress activation through the final retry. Cancel held input
when pairing completes or the session ends.

While `pointing()` is true, call `point(now, horizontalDps, verticalDps, devices.hid)`
after the app update for each fresh 50 Hz sample. Call `unavailable(devices.hid)`
on sensor error. Stop sampling on exit. The prototype ignores rates below
5 degrees per second, caps each axis at 32 counts per sample and ends
pointing after 250 ms without a fresh reading.

The two tools share an authenticated, encrypted, bonded link and a single
report map with mouse and consumer controls. The BLE stack stores bonds
in NVS. A static random address under `wolfy/hidAddr` keeps the HID
service cache separate from Nearby. No keyboard, macro or automatic
restart is provided.

Run `make check` for the controller and view tests. On the board, verify
[W02, W04, W08, W09 and W16–W19](../SPEC.md) including key and touch
cancellation, alternating Nearby and HID sessions, clean reconnection,
passkey failure, pointer orientation and drift, lost gyro samples, button
release, and shutdown while blank. Confirm actual host responses separately
from local notification success.
