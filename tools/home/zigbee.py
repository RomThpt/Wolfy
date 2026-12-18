"""Home Assistant ZHA profile for two devices on one owned coordinator."""

import json
import re

from profiles import HomeAssistant


# The template endpoint returns text. Emit JSON so the shared client can
# decode the registry metadata and states without interpreting sensor text.
SNAPSHOT = """
{% set light_entry = config_entry_id(light) %}
{% set sensor_entry = config_entry_id(sensor) %}
{{ {
    'entries': [light_entry, sensor_entry],
    'domain': config_entry_attr(light_entry, 'domain') if light_entry else none,
    'entry_state': config_entry_attr(light_entry, 'state') if light_entry else none,
    'parents': [device_attr(light, 'via_device_id'), device_attr(sensor, 'via_device_id')],
    'light_connections': (device_attr(light, 'connections') or []) | list,
    'sensor_connections': (device_attr(sensor, 'connections') or []) | list,
    'lamp': states(light),
    'sensor': states(sensor)
} | to_json }}
"""


def has_zigbee_address(connections):
    return isinstance(connections, list) and any(
        isinstance(connection, list) and len(connection) == 2
        and connection[0] == "zigbee" and isinstance(connection[1], str)
        and re.fullmatch(r"(?:[0-9a-f]{2}:){7}[0-9a-f]{2}", connection[1], re.IGNORECASE)
        for connection in connections
    )


class Zigbee(HomeAssistant):
    def __init__(self, config):
        super().__init__(config)
        self.entry = config.get("zha_entry_id", "")
        if not isinstance(self.entry, str) or not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", self.entry):
            raise ValueError("Expected the owner's ZHA config entry ID")
        self.snapshot = json.dumps({"template": SNAPSHOT, "variables": {
            "light": self.light, "sensor": self.sensor,
        }})

    def read(self):
        data = self._request("template", self.snapshot)
        if (not isinstance(data, dict) or data.get("entries") != [self.entry, self.entry]
                or data.get("domain") != "zha" or data.get("entry_state") != "loaded"):
            raise ValueError("Expected two entities on the configured ZHA coordinator")

        # A newer ZHA group has a synthetic device without an IEEE address.
        # Older ZHA groups use the coordinator device, which has no parent.
        parents = data.get("parents")
        if (not isinstance(parents, list) or len(parents) != 2
                or not all(isinstance(parent, str) and parent for parent in parents)
                or not has_zigbee_address(data.get("light_connections"))
                or not has_zigbee_address(data.get("sensor_connections"))):
            raise ValueError("Expected individual paired ZHA devices")

        lamp, sensor = data.get("lamp"), data.get("sensor")
        return (lamp.upper() if lamp in ("on", "off") else "NA",
                sensor if isinstance(sensor, str) and sensor not in ("", "unknown", "unavailable") else "NA")

    def set_power(self, on):
        lamp, _ = self.read()
        if lamp == "NA":
            raise ValueError("Lamp unavailable")
        return super().set_power(on)


def create_profile(config):
    return Zigbee(config)
