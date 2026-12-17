# Wolfy Beacon

Use **Nearby → Beacon** to find your own Nesso N1 with a phone. Choose
Beacon on the touchscreen or press KEY1 twice from Wi-Fi and release
KEY2. Opening Nearby alone starts no radio.

1. Note the temporary name on the display, for example `Wolfy-A4E9D1`.
2. On the phone, use a BLE viewer that displays nonconnectable
   advertisements. Look for that exact local name. The ordinary pairing
   list may omit it. No pairing or network is required.
3. Choose **Stop** on the board when finished. Leaving Nearby, switching
   modes or blanking the screen also ends the session. The upper limit is
   two minutes. Wake does not restart the beacon.

Each activation generates a fresh non-resolvable private BLE address and
a separate random six-digit hexadecimal suffix. The advertisement contains
the BLE flags and the temporary name. It carries no battery level, user
identifier or serial number. Wolfy accepts no connections in this mode
and does not look for other devices. Anyone nearby can observe the
advertisement. Names can coincide and phones can cache stale entries.
Use this as a short-lived presence indicator, never as proof of identity.

If BLE setup or private address selection fails, **Start failed** appears.
Other wireless sessions stay blocked during shutdown retries. Wait until
**Stopping** clears before retrying.

## Verification

[Host checks](../README.md#host-checks) use a fake NimBLE interface.
Studio shows an example name and simulates the timeout without Bluetooth.
Use Play or Step in Studio to advance time. Hardware tests remain under
[issue #8](https://github.com/RomThpt/Wolfy/issues/8). For
[W14 and W16](../SPEC.md), confirm that the advertised name matches the
display, addresses and names change across sessions, connections are
unavailable and advertising ceases on stop, mode change, timeout and
blanking. Check with an independent BLE viewer on a phone.
