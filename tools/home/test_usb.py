"""Exercise the CLI through an isolated pseudo-terminal and loopback hub."""

import http.server
import json
import os
from pathlib import Path
import pty
import select
import signal
import subprocess
import sys
import tempfile
import threading
import unittest


class Hub(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def respond(self, obj):
        self.send_response(200)
        self.end_headers()
        self.wfile.write(json.dumps(obj).encode())

    def do_GET(self):
        entity = self.path.removeprefix("/api/states/")
        state = self.server.lamp if entity == "light.desk" else "21 C"
        self.respond({"entity_id": entity, "state": state})

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        self.server.calls.append((self.path, json.loads(body)))
        self.server.lamp = "on"
        self.respond([])


class USBTest(unittest.TestCase):
    def test_round_trip(self):
        hub = http.server.HTTPServer(("127.0.0.1", 0), Hub)
        hub.calls = []
        hub.lamp = "off"
        self.addCleanup(hub.server_close)
        worker = threading.Thread(target=hub.serve_forever, daemon=True)
        worker.start()
        self.addCleanup(hub.shutdown)
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)

        def exchange(request):
            os.write(master, request)
            reply = b""
            while not reply.endswith(b"\n"):
                self.assertTrue(select.select([master], [], [], 3)[0])
                data = os.read(master, 64)
                self.assertTrue(data)
                reply += data
            return reply

        with tempfile.NamedTemporaryFile(mode="w") as config:
            json.dump({"profile": "home", "url": f"http://127.0.0.1:{hub.server_port}",
                       "light": "light.desk", "sensor": "sensor.room"}, config)
            config.flush()
            cmd = [sys.executable, "-B", str(Path(__file__).with_name("bridge.py")),
                   "--config", config.name, "--port", os.ttyname(slave)]
            with subprocess.Popen(cmd, stdout=subprocess.PIPE,
                                  env={"WOLFY_HOME_TOKEN": "fixture"}) as process:
                try:
                    self.assertTrue(select.select([process.stdout], [], [], 3)[0])
                    self.assertIn(b"ready", process.stdout.readline())
                    reply = exchange(b"WH1 00000001 READ 00000000\n")
                    self.assertTrue(reply.endswith(b" H 0 21 C\n"))
                    command = b"WH1 00000002 ON " + reply.split()[2] + b"\n"
                    self.assertTrue(exchange(command).endswith(b" H 1 21 C\n"))
                    self.assertTrue(exchange(command).endswith(b" H - NA\n"))
                    self.assertEqual(hub.calls, [("/api/services/light/turn_on", {"entity_id": "light.desk"})])
                    process.send_signal(signal.SIGINT)
                    self.assertEqual(process.wait(timeout=3), 0)
                finally:
                    if process.poll() is None:
                        process.kill()
