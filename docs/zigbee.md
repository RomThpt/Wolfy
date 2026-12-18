# Zigbee through Home

Use Home on Wolfy to switch one paired Zigbee light and read one paired
Zigbee sensor. The Mac bridge uses the owner's Home Assistant hub. Its
[ZHA integration](https://www.home-assistant.io/integrations/zha/) talks
to the coordinator. The Nesso N1 uses USB and starts with Home idle.

## Set up the coordinator and bridge

1. Set up ZHA with a coordinator you own. Pair the light and sensor in
   ZHA and check that both report their state in Home Assistant. Choose
   the entity IDs of the individual paired devices.
2. In Home Assistant's template editor, run the following with your two
   IDs. Both lines must return the same config entry ID. Use that ID as
   `zha_entry_id` in the bridge configuration.

```jinja
{{ config_entry_id('light.desk') }}
{{ config_entry_id('sensor.room_temperature') }}
```

3. Use a private configuration file and the origin requirements from
   [Home setup](home.md#set-up-the-mac). Substitute your values.

```json
{
  "profile": "zigbee",
  "url": "https://hub.example.org:8123",
  "zha_entry_id": "01KEXAMPLE0123456789ABCDEFG",
  "light": "light.desk",
  "sensor": "sensor.room_temperature"
}
```

4. Start the bridge using that file and the board's USB port. The template
   endpoint requires a Home Assistant administrator token. Use it only on
   a trusted Mac and enter it at the private prompt in Home setup. Open
   **Home**, select **Read** and check for the **Zigbee** profile on screen.
   A fresh lamp state enables **On** and **Off** for ten seconds.

The bridge checks both registry bindings on each read and before a light
command. It requires the selected ZHA entry to be loaded and both entities
to belong to individual devices with Zigbee addresses. Keep pairing and
permit-join under the owner's control in ZHA. Wolfy sends only the selected
light action and refreshes the hub's reported states.

## Disconnects and verification

If the hub, registry binding or light becomes unavailable, the bridge
requires another successful Read before a write. If a lamp command was
already dispatched, check the reported light state after reconnecting.
See [Home cancellation](home.md#results-and-cancellation) for the controls
and timeout behavior.

Run `python3 -B -m unittest discover -s tools/home` for loopback tests
covering ZHA binding, On, Off, reported state and disconnect handling. The
fixture simulates the hub's HTTP responses. The Nesso N1, real coordinator,
paired light and sensor require board validation under
[#8](https://github.com/RomThpt/Wolfy/issues/8). Use W16 from the
[specification](../SPEC.md) for entry, cancellation, blanking and wake. W15
covers the radio energy screen. Home delegates Zigbee traffic to the
coordinator.
