import json
import os
import tempfile
import unittest
from unittest.mock import patch

import bridge
import profiles


CONFIG = {"profile": "home", "url": "https://hub.invalid:8123",
          "light": "light.desk", "sensor": "sensor.room"}


class BridgeTests(unittest.TestCase):
    def setUp(self):
        env = patch.dict(os.environ, {"WOLFY_HOME_TOKEN": "fixture"})
        env.start()
        self.addCleanup(env.stop)
        self.usb = bridge.Bridge(CONFIG)
        self.calls = []
        self.power = "off"
        self.sensor = "19 C"
        self.hub = self.usb.adapter
        self.hub._request = self.request

    def request(self, path, body=None):
        self.calls.append((path, body))
        if path.startswith("services/"):
            self.assertEqual(json.loads(body), {"entity_id": CONFIG["light"]})
            return []
        entity = path.split("/")[1]
        self.assertIn(entity, (CONFIG["light"], CONFIG["sensor"]))
        return {"entity_id": entity, "state": self.power if entity == CONFIG["light"] else self.sensor}

    def read(self):
        response = self.usb.reply(b"WH1 00000001 READ 00000000\n")
        self.assertRegex(response, rb"^WH1 00000001 [0-9a-f]{8} H 0 19 C\n$")
        return response.split()[2]

    def test_explicit_commands_and_observed_state(self):
        self.assertEqual(self.calls, [])
        key = self.read()
        request = b"WH1 00000002 ON " + key + b"\n"
        reply = self.usb.reply(request)
        self.assertEqual(self.calls[2][0], "services/light/turn_on")
        self.assertTrue(reply.endswith(b" H 0 19 C\n"))  # Hub still reports off.
        self.assertEqual(len(self.calls), 5)
        self.assertTrue(self.usb.reply(request).endswith(b" H - NA\n"))
        self.assertEqual(len(self.calls), 5)
        key = self.read()
        self.usb.reply(b"WH1 00000003 OFF " + key + b"\n")
        self.assertEqual(self.calls[-3][0], "services/light/turn_off")

    def test_missing_expired_and_unrecognized_commands(self):
        self.assertIsNone(self.usb.reply(b"WH1 00000001 TOGGLE 00000000\n"))
        self.assertIsNone(self.usb.reply(b"WH1 00000001 ON 00000000 light.other\n"))
        self.assertTrue(self.usb.reply(b"WH1 00000001 ON 00000000\n").endswith(b" H - NA\n"))
        self.assertFalse(self.calls)
        key = self.read()
        self.usb.expires = 0
        self.assertTrue(self.usb.reply(b"WH1 00000002 ON " + key + b"\n").endswith(b" H - NA\n"))
        self.assertEqual(len(self.calls), 2)

    def test_unavailable_and_malformed_readings(self):
        self.power = "unavailable"
        self.sensor = "text\nframe"
        line = b"WH1 00000001 READ 00000000\n"
        self.assertEqual(self.usb.reply(line), b"WH1 00000001 00000000 H - NA\n")
        self.hub._request = lambda path: {"entity_id": "light.other", "state": "on"}
        self.assertTrue(self.usb.reply(line).endswith(b" H - NA\n"))
        self.hub._request = unittest.mock.Mock(side_effect=TimeoutError)
        self.assertTrue(self.usb.reply(line).endswith(b" H - NA\n"))

    def test_owner_config_and_fixed_destinations(self):
        with tempfile.NamedTemporaryFile() as config:
            config.write(json.dumps(CONFIG).encode())
            config.flush()
            self.assertEqual(bridge.load_config(config.name), CONFIG)
            os.chmod(config.name, 0o644)
            with self.assertRaises(ValueError):
                bridge.load_config(config.name)
        for field in ({"light": "light.all"}, {"light": "switch.desk"}, {"profile": "unknown"},
                      {"url": "http://hub.invalid"}, {"url": "https://user@hub.invalid"},
                      {"sensor": "sensor.room/other"}):
            with self.assertRaises(ValueError):
                bridge.Bridge({**CONFIG, **field})
        with patch.dict(os.environ, {}, clear=True), self.assertRaises(ValueError):
            bridge.Bridge(CONFIG)

    def test_http_request_and_redirect_rejection(self):
        with patch("profiles.http.client.HTTPSConnection") as factory:
            hub = profiles.create_profile(CONFIG)
            response = factory.return_value.getresponse.return_value
            response.status = 302
            with self.assertRaises(OSError):
                hub.set_power(True)
            factory.assert_called_once_with("hub.invalid", 8123, timeout=1.5)
            connection = factory.return_value
            self.assertEqual(connection.request.call_args.args[:2], ("POST", "/api/services/light/turn_on"))
            self.assertEqual(connection.request.call_args.args[3]["Authorization"], "Bearer fixture")
            connection.close.assert_called_once()


if __name__ == "__main__":
    unittest.main()
