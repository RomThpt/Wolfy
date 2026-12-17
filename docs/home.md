# Home

Use the Nesso N1 as a USB control for one light and one sensor on a
Home Assistant hub you operate. The Mac runs a foreground bridge. Wolfy
does not join a network or store hub credentials.
Use the [Zigbee profile](zigbee.md) for devices paired through ZHA.

## Set up the Mac

Use Python 3.10 or later on macOS, a USB data cable and the board's USB
CDC port. Stop any serial monitor, updater or theme transfer first.
Use a trusted Mac and board. The local serial link trusts the attached
device. Anyone with access to it could operate the configured light.

1. Choose one `light` and one `sensor` entity in Home Assistant. Use an
   individual light, never a group. Check the hub's
   [REST API](https://contributors.home-assistant.io/core/internals/rest-api/)
   and use a dedicated account with the access it needs.
2. Save the following JSON outside the repository as
   `~/.config/wolfy/home.json`. Replace the example origin and entity IDs.
   The file must belong to your account. Set permissions with
   `chmod 600 ~/.config/wolfy/home.json`. Use HTTPS with a trusted
   certificate. HTTP is accepted only on `127.0.0.1` or `[::1]`.

```json
{
  "profile": "home",
  "url": "https://hub.example.org:8123",
  "light": "light.desk",
  "sensor": "sensor.room_temperature"
}
```

3. Keep the hub's long-lived access token private. Enter it at the
   hidden prompt below in zsh. Substitute the actual device port.

```sh
(
  read -rs 'WOLFY_HOME_TOKEN?Home Assistant token: '
  echo
  export WOLFY_HOME_TOKEN
  python3 -B tools/home/bridge.py --config ~/.config/wolfy/home.json --port /dev/cu.usbmodemEXAMPLE
)
```

4. Open **Home** and select **Read**. KEY1 cycles through Read, On and Off.
   Release KEY2 to activate the selected control. The screen shows the
   bridge profile, the light state and the raw sensor value in its configured
   unit. A reading expires after ten seconds. Select Read again to refresh.

Use the [Thread profile](thread.md) for a CoAP endpoint on an owned
Thread mesh with an explicit border router.

## Results and cancellation

On and Off require a recent known lamp state. Each action targets only
the configured light. After sending a request, the bridge reads both
entities again. If the light state differs, **Not confirmed** appears.
Use Read again after the device settles. The displayed value is the
hub's report, which may lag behind the physical light.

An unavailable entity shows N/A or NA. Sensor values must fit 16 printable
ASCII characters. Check the hub, account and entity IDs if either reading
is missing. A missing bridge, a disconnected cable or a malformed reply
leaves the controls disabled. Check the port and select Read again.

Cancel, Back, blanking or six seconds without a reply ends the wait.
An action already dispatched to the hub can still take effect. Wolfy
never repeats it automatically. Stop the bridge with Ctrl-C before
switching USB tools. Restart it to select another private profile.

## Offline verification

Studio uses a local example lamp and sensor, with no USB or hub access.
Run `python3 -B -m unittest discover -s tools/home` for the Python tests.
The integration test uses a pseudo-terminal and a loopback HTTP fixture.
Run [the project checks](../README.md#host-checks) for the firmware and
Studio. Actual USB connection, controls, wake and hub behavior remain
board checks under [#8](https://github.com/RomThpt/Wolfy/issues/8).
