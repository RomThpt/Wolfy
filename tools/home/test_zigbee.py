"""Exercise the Zigbee profile and USB frames against a loopback ZHA fixture."""

import http.server
import json
import os
import threading
import unittest
from unittest.mock import patch

from bridge import Bridge


ENTRY = "owner_zha_entry"
ENTITIES = {"light": "light.desk", "sensor": "sensor.room"}
READ = b"WH1 00000001 READ 00000000\n"
UNAVAILABLE = b"WH1 00000001 00000000 Z - NA\n"
TEMPLATE = "/api/template"
TURN_ON = "/api/services/light/turn_on"
TURN_OFF = "/api/services/light/turn_off"


class Hub(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        self.server.calls.append((self.path, body, self.headers["Authorization"]))
        if self.path == self.server.disconnect:
            self.close_connection = True
            return
        if self.path == TEMPLATE:
            data, content_type = self.server.snapshot, "text/plain"
        elif self.path in (TURN_ON, TURN_OFF):
            if self.server.update_lamp:
                self.server.snapshot["lamp"] = "on" if self.path == TURN_ON else "off"
            data, content_type = [], "application/json"
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.end_headers()
        self.wfile.write(json.dumps(data).encode())


class ZigbeeTests(unittest.TestCase):
    def setUp(self):
        env = patch.dict(os.environ, {"WOLFY_HOME_TOKEN": "fixture"})
        env.start()
        self.addCleanup(env.stop)
        self.hub = http.server.HTTPServer(("127.0.0.1", 0), Hub)
        self.hub.calls = []
        self.hub.disconnect = None
        self.hub.update_lamp = True
        self.hub.snapshot = {
            "entries": [ENTRY, ENTRY], "domain": "zha", "entry_state": "loaded",
            "parents": ["coordinator", "coordinator"],
            "light_connections": [["zigbee", "00:11:22:33:44:55:66:77"]],
            "sensor_connections": [["zigbee", "00:11:22:33:44:55:66:88"]],
            "lamp": "off", "sensor": "19.5",
        }
        self.addCleanup(self.hub.server_close)
        worker = threading.Thread(target=self.hub.serve_forever, daemon=True)
        worker.start()
        self.addCleanup(worker.join, 2)
        self.addCleanup(self.hub.shutdown)
        self.config = {"profile": "zigbee", "url": f"http://127.0.0.1:{self.hub.server_port}",
                       "zha_entry_id": ENTRY, **ENTITIES}
        self.usb = Bridge(self.config)

    def command(self, action=b"ON"):
        response = self.usb.reply(READ)
        self.assertRegex(response, rb"^WH1 00000001 (?!00000000)[0-9a-f]{8} Z [01] 19\.5\n$")
        return b"WH1 00000002 " + action + b" " + response.split()[2] + b"\n"

    def paths(self):
        return [path for path, _, _ in self.hub.calls]

    def test_on_and_off_use_only_the_configured_light(self):
        self.assertEqual(self.hub.calls, [])
        self.assertEqual(self.usb.reply(b"WH1 00000002 ON 00000000\n"),
                         b"WH1 00000002 00000000 Z - NA\n")
        self.assertEqual(self.hub.calls, [])
        self.assertTrue(self.usb.reply(self.command()).endswith(b" Z 1 19.5\n"))
        self.assertTrue(self.usb.reply(self.command(b"OFF")).endswith(b" Z 0 19.5\n"))
        self.assertEqual(self.paths(), [TEMPLATE, TEMPLATE, TURN_ON, TEMPLATE,
                                       TEMPLATE, TEMPLATE, TURN_OFF, TEMPLATE])
        for path, body, auth in self.hub.calls:
            self.assertEqual(auth, "Bearer fixture")
            if path == TEMPLATE:
                self.assertEqual(body["variables"], ENTITIES)
                self.assertIn("config_entry_id(light)", body["template"])
                self.assertIn("config_entry_id(sensor)", body["template"])
                self.assertIn("to_json", body["template"])
            else:
                self.assertEqual(body, {"entity_id": ENTITIES["light"]})

    def test_missing_and_changed_bindings_fail_closed(self):
        for changes in ({"entries": [ENTRY, "other"]}, {"entries": [None, ENTRY]},
                        {"entries": ["other", "other"]}, {"domain": "matter"},
                        {"entry_state": "not_loaded"}, {"parents": [None, "coordinator"]},
                        {"light_connections": []}, {"sensor_connections": [["zigbee", "group-1"]]}):
            with self.subTest(changes=changes):
                command = self.command()
                original = self.hub.snapshot.copy()
                self.hub.snapshot.update(changes)
                self.assertTrue(self.usb.reply(command).endswith(b" Z - NA\n"))
                self.assertEqual(self.usb.reply(READ), UNAVAILABLE)
                self.hub.snapshot = original
        self.assertEqual(set(self.paths()), {TEMPLATE})

    def test_unavailable_sensor_and_lamp(self):
        command = self.command()
        self.hub.snapshot.update(lamp="unavailable", sensor="unknown")
        self.assertTrue(self.usb.reply(command).endswith(b" Z - NA\n"))
        self.assertEqual(self.usb.reply(READ), UNAVAILABLE)
        self.hub.snapshot["lamp"] = "off"
        self.assertTrue(self.usb.reply(READ).endswith(b" Z 0 NA\n"))
        self.assertEqual(set(self.paths()), {TEMPLATE})

    def test_disconnect_consumes_the_key_and_read_recovers(self):
        command = self.command()
        self.hub.disconnect = TURN_ON
        self.assertTrue(self.usb.reply(command).endswith(b" Z - NA\n"))
        self.assertTrue(self.usb.reply(command).endswith(b" Z - NA\n"))
        self.assertEqual(self.paths(), [TEMPLATE, TEMPLATE, TURN_ON])
        self.hub.disconnect = TEMPLATE
        self.assertEqual(self.usb.reply(READ), UNAVAILABLE)
        self.hub.disconnect = None
        self.assertTrue(self.usb.reply(READ).endswith(b" Z 0 19.5\n"))

    def test_service_ack_is_not_reported_as_lamp_state(self):
        self.hub.update_lamp = False
        self.assertTrue(self.usb.reply(self.command()).endswith(b" Z 0 19.5\n"))

    def test_entry_id_is_required(self):
        for entry in (None, "", "bad entry"):
            with self.subTest(entry=entry), self.assertRaises(ValueError):
                Bridge({**self.config, "zha_entry_id": entry})
        self.assertEqual(self.hub.calls, [])
