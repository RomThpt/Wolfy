import ipaddress
import json
import socket
import socketserver
import subprocess
import threading
import unittest
from unittest.mock import patch

from bridge import Bridge


CONFIG = {
    "profile": "thread",
    "omr_prefix": "fd42:71:10:2::/64",
    "endpoint": "fd42:71:10:2::13",
    "border_router": "fe80::a",
    "interface": "en0",
    "path": "/test/lamp",
}
ROUTE = """   route to: fd42:71:10:2::13
destination: fd42:71:10:2::
       mask: ffff:ffff:ffff:ffff::
    gateway: fe80::a%en0
  interface: en0
      flags: <UP,GATEWAY,DONE>
"""
READ = b"WH1 00000001 READ 00000000\n"
PATH_OPTIONS = b"\xb4test\x04lamp"


class FixtureEndpoint(socketserver.BaseRequestHandler):
    def handle(self):
        packet, peer = self.request
        server = self.server
        server.packets.append(packet)
        if packet[0] != 0x48 or not packet[12:].startswith(PATH_OPTIONS):
            return
        options = packet[12 + len(PATH_OPTIONS):]
        if packet[1] == 1 and options == b"\x61\x32":
            payload = json.dumps({"lamp": server.lamp, "sensor": "22 C"}).encode()
            response = b"\x68\x45" + packet[2:12] + b"\xc1\x32\xff" + payload
        elif packet[1] == 3 and options.startswith(b"\x11\x32\xff"):
            if server.apply_write:
                server.lamp = json.loads(options[3:])["lamp"]
            response = b"\x68\x44" + packet[2:12]
        else:
            return
        peer.sendto(response, self.client_address)


class UDPServer(socketserver.UDPServer):
    address_family = socket.AF_INET6


class ThreadTests(unittest.TestCase):
    def setUp(self):
        route = patch("thread.subprocess.run")
        self.route = route.start()
        self.route.return_value.stdout = ROUTE
        self.addCleanup(route.stop)
        self.bridge = Bridge(CONFIG)

    def test_round_trip_and_verified_state(self):
        with UDPServer(("::1", 0), FixtureEndpoint) as endpoint:
            endpoint.packets = []
            endpoint.lamp = "OFF"
            endpoint.apply_write = True
            worker = threading.Thread(target=endpoint.serve_forever, daemon=True)
            worker.start()
            try:
                # The config is validated above. Use IPv6 loopback for the transport fixture.
                self.bridge.adapter.address = ipaddress.IPv6Address("::1")
                self.bridge.adapter.port = endpoint.server_address[1]
                reply = self.bridge.reply(READ)
                self.assertTrue(reply.endswith(b" T 0 22 C\n"))

                on = b"WH1 00000002 ON " + reply.split()[2] + b"\n"
                reply = self.bridge.reply(on)
                self.assertTrue(reply.endswith(b" T 1 22 C\n"))
                self.assertTrue(self.bridge.reply(on).endswith(b" T - NA\n"))

                # The endpoint can acknowledge a write while its state is still unchanged.
                reply = self.bridge.reply(READ)
                endpoint.apply_write = False
                off = b"WH1 00000003 OFF " + reply.split()[2] + b"\n"
                self.assertTrue(self.bridge.reply(off).endswith(b" T 1 22 C\n"))
                self.assertEqual([packet[1] for packet in endpoint.packets], [1, 3, 1, 1, 3, 1])
                self.assertTrue(endpoint.packets[1].endswith(b'{"lamp":"ON"}'))
                self.assertTrue(endpoint.packets[4].endswith(b'{"lamp":"OFF"}'))
                self.assertEqual(self.route.call_count, len(endpoint.packets))
            finally:
                endpoint.shutdown()
                worker.join()

    def test_rejects_out_of_scope_configuration(self):
        for field in ({"endpoint": "::ffff:192.0.2.1"}, {"endpoint": "fd42:71:10:3::13"},
                      {"endpoint": "fd42:71:10:2::13%en0"}, {"endpoint": None},
                      {"omr_prefix": "fd42::/16"}, {"omr_prefix": "2001:db8::/64"},
                      {"border_router": "fd42:71:10:2::1"}, {"interface": "../en0"},
                      {"path": "/test/lamp?group=all"}, {"path": "/../lamp"},
                      {"port": True}, {"port": 65536}):
            with self.subTest(field=field), self.assertRaises(ValueError):
                Bridge({**CONFIG, **field})
        self.route.assert_not_called()

    def test_requires_matching_border_route_on_every_exchange(self):
        with patch("thread.socket.socket") as factory:
            for output in (ROUTE.replace("fe80::a%", "fe80::b%"),
                           ROUTE.replace("%en0", "%en1"),
                           ROUTE.replace("interface: en0", "interface: en1"),
                           ROUTE.replace("destination: fd42:71:10:2::", "destination: default"),
                           ROUTE.replace("mask: ffff:ffff:ffff:ffff::", "mask: ffff:ffff::"),
                           ROUTE.replace("DONE", "REJECT"), ""):
                self.route.return_value.stdout = output
                self.assertTrue(self.bridge.reply(READ).endswith(b" T - NA\n"))
            self.route.side_effect = subprocess.TimeoutExpired("route", 0.5)
            self.assertTrue(self.bridge.reply(READ).endswith(b" T - NA\n"))
            factory.assert_not_called()

    def test_explicit_host_route(self):
        self.route.return_value.stdout = ROUTE.replace(
            "destination: fd42:71:10:2::\n       mask: ffff:ffff:ffff:ffff::",
            "destination: fd42:71:10:2::13",
        ).replace("UP,GATEWAY,DONE", "UP,GATEWAY,HOST,DONE")
        self.bridge.adapter._check_route()
        self.assertEqual(self.route.call_args.args[0],
                         ["/sbin/route", "-n", "get", "-inet6", CONFIG["endpoint"]])

    def test_disconnect_or_interrupt_consumes_write_without_retry(self):
        for error in (TimeoutError, KeyboardInterrupt):
            with self.subTest(error=error), patch("thread.socket.socket") as factory:
                peer = factory.return_value.__enter__.return_value
                peer.send.side_effect = len
                self.bridge.key = "12345678"
                self.bridge.expires = float("inf")
                peer.recv.side_effect = error
                on = b"WH1 00000002 ON 12345678\n"
                if error is KeyboardInterrupt:
                    with self.assertRaises(KeyboardInterrupt):
                        self.bridge.reply(on)
                else:
                    self.assertTrue(self.bridge.reply(on).endswith(b" T - NA\n"))
                self.assertTrue(self.bridge.reply(on).endswith(b" T - NA\n"))
                factory.assert_called_once_with(socket.AF_INET6, socket.SOCK_DGRAM)
                factory.return_value.__exit__.assert_called_once()
                peer.connect.assert_called_once_with((CONFIG["endpoint"], 5683, 0, 0))
                self.assertEqual(peer.send.call_count, 1)

    def test_malformed_replies_never_enable_write(self):
        with patch("thread.socket.socket") as factory:
            peer = factory.return_value.__enter__.return_value
            peer.send.side_effect = len
            for code, identity, body in (
                (69, b"wrongtoken", b'\xc1\x32\xff{"lamp":"ON"}'),
                (132, b"abcdefghij", b'\xc1\x32\xff{"lamp":"ON"}'),
                (69, b"abcdefghij", b'\xff{"lamp":"ON"}'),
                (69, b"abcdefghij", b"\xc1\x32\xff"),
                (69, b"abcdefghij", b"\xc1\x32\xff[]"),
                (69, b"abcdefghij", b'\xc1\x32\xff{"lamp":[],"sensor":{}}'),
                (69, b"abcdefghij", b"\xf1"),
                (69, b"abcdefghij", b"\xc1\x32\xff" + b"x" * 512),
            ):
                peer.recv.return_value = bytes([0x68, code]) + identity + body
                with patch("thread.secrets.token_bytes", return_value=b"abcdefghij"):
                    self.assertTrue(self.bridge.reply(READ).endswith(b" T - NA\n"))
        self.assertIsNone(self.bridge.key)
