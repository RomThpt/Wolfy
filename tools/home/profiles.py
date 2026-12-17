"""Adapters return a fresh (lamp, sensor) pair after each request."""

import http.client
import json
import os
from pathlib import Path
import re
from urllib.parse import urlsplit


class HomeAssistant:
    def __init__(self, config):
        url = urlsplit(config.get("url", ""))
        if (not url.hostname or url.username is not None or url.path not in ("", "/")
                or url.query or url.fragment):
            raise ValueError("Expected a hub origin")
        if url.scheme == "https":
            self.connection = http.client.HTTPSConnection
        elif url.scheme == "http" and url.hostname in ("127.0.0.1", "::1"):
            self.connection = http.client.HTTPConnection
        else:
            raise ValueError("Use HTTPS or a loopback connection")
        self.host, self.port = url.hostname, url.port
        self.light, self.sensor = config.get("light", ""), config.get("sensor", "")
        for domain, entity in (("light", self.light), ("sensor", self.sensor)):
            if not re.fullmatch(domain + r"\.[a-z0-9_]+", entity) or entity.endswith(".all"):
                raise ValueError("Expected one entity per domain")
        self.token = os.environ.get("WOLFY_HOME_TOKEN")
        if not self.token:
            raise ValueError("Missing hub token")

    def _request(self, path, body=None):
        # Connect directly to the configured origin. Never follow a redirect.
        conn = self.connection(self.host, self.port, timeout=1.5)
        try:
            conn.request("GET" if body is None else "POST", "/api/" + path, body,
                         {"Authorization": "Bearer " + self.token, "Content-Type": "application/json"})
            response = conn.getresponse()
            if response.status != 200:
                raise OSError("Hub unavailable")
            data = response.read(65537)
            if len(data) > 65536:
                raise ValueError("Response too long")
            return json.loads(data)
        except http.client.HTTPException as exc:
            raise OSError("Hub unavailable") from exc
        finally:
            conn.close()

    def _state(self, entity):
        try:
            data = self._request("states/" + entity)
        except (OSError, ValueError):
            return None
        if not isinstance(data, dict) or data.get("entity_id") != entity:
            return None
        state = data.get("state")
        if not isinstance(state, str) or state in ("unknown", "unavailable", ""):
            return None
        return state

    def read(self):
        state = self._state(self.light)
        lamp = state.upper() if state in ("on", "off") else "NA"
        return lamp, self._state(self.sensor) or "NA"

    def set_power(self, on):
        service = "turn_on" if on else "turn_off"
        self._request("services/light/" + service, json.dumps({"entity_id": self.light}))
        return self.read()


def create_profile(config):
    profile = config.get("profile")
    if profile == "home":
        return HomeAssistant(config)
    if profile not in ("zigbee", "thread") or not Path(__file__).with_name(profile + ".py").is_file():
        raise ValueError("Unavailable profile")
    if profile == "zigbee":
        from zigbee import create_profile as create
    else:
        from thread import create_profile as create
    return create(config)
