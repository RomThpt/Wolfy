"""CoAP adapter for one owned endpoint behind an explicit Thread border router."""

import ipaddress
import json
import re
import secrets
import socket
import subprocess


ULA = ipaddress.IPv6Network("fd00::/8")
MAX_DATAGRAM = 512
JSON_FORMAT = 50


def _literal(config, key, parse):
    value = config.get(key)
    if not isinstance(value, str) or "%" in value:
        raise ValueError(f"Expected an IPv6 literal for {key}")
    return parse(value)


def _option_number(packet, offset, nibble):
    if nibble < 13:
        return nibble, offset
    size = nibble - 12
    if size > 2 or offset + size > len(packet):
        raise ValueError("Invalid CoAP option")
    base = 13 if size == 1 else 269
    return base + int.from_bytes(packet[offset:offset + size], "big"), offset + size


def _payload(packet, offset):
    content_format = None
    option = 0
    while offset < len(packet):
        header = packet[offset]
        offset += 1
        if header == 0xff and offset < len(packet):
            return content_format, packet[offset:]
        delta, offset = _option_number(packet, offset, header >> 4)
        length, offset = _option_number(packet, offset, header & 15)
        option += delta
        end = offset + length
        if end > len(packet) or option & 1:
            raise ValueError("Unsupported CoAP response option")
        if option == 12:
            if content_format is not None or length > 2:
                raise ValueError("Invalid CoAP content format")
            content_format = int.from_bytes(packet[offset:end], "big")
        offset = end
    return content_format, b""


class ThreadEndpoint:
    def __init__(self, config):
        self.prefix = _literal(config, "omr_prefix", ipaddress.IPv6Network)
        self.address = _literal(config, "endpoint", ipaddress.IPv6Address)
        if (self.prefix.prefixlen != 64 or not self.prefix.subnet_of(ULA)
                or self.address not in self.prefix or self.address == self.prefix.network_address):
            raise ValueError("Expected a unicast endpoint in the configured ULA OMR /64")

        self.gateway = _literal(config, "border_router", ipaddress.IPv6Address)
        self.interface = config.get("interface", "")
        if (not self.gateway.is_link_local
                or not isinstance(self.interface, str)
                or not re.fullmatch(r"[a-zA-Z][a-zA-Z0-9]{0,14}", self.interface)):
            raise ValueError("Expected a link-local border router and a Mac interface")

        self.port = config.get("port", 5683)
        if type(self.port) is not int or not 1 <= self.port <= 65535:
            raise ValueError("Invalid CoAP port")
        path = config.get("path", "")
        if not isinstance(path, str) or not re.fullmatch(r"(/[a-zA-Z0-9_-]{1,12}){1,4}", path):
            raise ValueError("Expected a single CoAP resource path")
        segments = path[1:].encode("ascii").split(b"/")
        first, *rest = segments
        self.path_options = bytes([0xb0 | len(first)]) + first
        for segment in rest:
            self.path_options += bytes([len(segment)]) + segment

    def _check_route(self):
        try:
            result = subprocess.run(
                ["/sbin/route", "-n", "get", "-inet6", str(self.address)],
                check=True, capture_output=True, timeout=0.5, text=True,
            )
            fields = dict(line.strip().split(": ", 1) for line in result.stdout.splitlines()
                          if ": " in line)
            gateway, _, scope = fields["gateway"].partition("%")
            destination = ipaddress.IPv6Address(fields["destination"])
            flags = set(fields["flags"].strip("<>").split(","))
            if "HOST" in flags:
                scoped_route = destination == self.address
            else:
                scoped_route = (destination == self.prefix.network_address
                                and ipaddress.IPv6Address(fields["mask"]) == self.prefix.netmask)
            if (ipaddress.IPv6Address(gateway) == self.gateway
                    and scope in ("", self.interface)
                    and fields["interface"] == self.interface
                    and scoped_route
                    and {"UP", "GATEWAY"} <= flags
                    and not {"REJECT", "BLACKHOLE"}.intersection(flags)):
                return
        except (subprocess.SubprocessError, KeyError, ValueError):
            pass
        raise OSError("Thread border router route unavailable")

    def _exchange(self, body=None):
        self._check_route()
        # Send once and require a piggybacked ACK. Keep each exchange isolated.
        identity = secrets.token_bytes(10)  # Two-byte message ID, eight-byte token.
        get = body is None
        message = bytes([0x48, 1 if get else 3]) + identity + self.path_options
        if get:
            message += bytes([0x61, JSON_FORMAT])  # Accept (17), after Uri-Path (11).
        else:
            message += bytes([0x11, JSON_FORMAT, 0xff]) + body  # Content-Format (12).
        with socket.socket(socket.AF_INET6, socket.SOCK_DGRAM) as peer:
            peer.settimeout(1.5)
            peer.connect((str(self.address), self.port, 0, 0))
            if peer.send(message) != len(message):
                raise OSError("Short CoAP write")
            packet = peer.recv(MAX_DATAGRAM + 1)

        response_code = 69 if get else 68  # 2.05 Content or 2.04 Changed.
        if len(packet) > MAX_DATAGRAM or not packet.startswith(bytes([0x68, response_code]) + identity):
            raise ValueError("Unexpected CoAP response")
        content_format, payload = _payload(packet, 12)
        if (get and (content_format != JSON_FORMAT or not payload)) or (not get and payload):
            raise ValueError("Unexpected CoAP response payload")
        return payload

    def read(self):
        data = json.loads(self._exchange().decode("utf-8"))
        if not isinstance(data, dict):
            raise ValueError("Expected an endpoint state")
        lamp = data.get("lamp")
        return lamp if lamp in ("ON", "OFF") else "NA", data.get("sensor")

    def set_power(self, on):
        self._exchange(b'{"lamp":"ON"}' if on else b'{"lamp":"OFF"}')
        return self.read()


def create_profile(config):
    return ThreadEndpoint(config)
