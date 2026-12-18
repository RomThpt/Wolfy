"""Pair two owned Wolfy boards and up to two Mesh relays over local USB."""

import argparse
from contextlib import ExitStack, contextmanager
import fcntl
import os
import secrets
import select
import struct
import sys
import termios
import time
import tty
import zlib


@contextmanager
def open_port(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        fcntl.ioctl(fd, termios.TIOCEXCL)
        original = termios.tcgetattr(fd)
        try:
            tty.setraw(fd)
            attrs = termios.tcgetattr(fd)
            attrs[4] = attrs[5] = termios.B115200
            termios.tcsetattr(fd, termios.TCSAFLUSH, attrs)
            yield fd
        finally:
            try:
                termios.tcsetattr(fd, termios.TCSANOW, original)
            except (OSError, termios.error):
                pass
    finally:
        os.close(fd)


def write(fd, data, deadline):
    remaining = memoryview(data)
    while remaining:
        if not select.select([], [fd], [], max(0, deadline - time.monotonic()))[1]:
            raise TimeoutError
        count = os.write(fd, remaining)
        if not count:
            raise OSError("USB disconnected")
        remaining = remaining[count:]


def read(fd, count, deadline):
    data = bytearray()
    while len(data) < count:
        if not select.select([fd], [], [], max(0, deadline - time.monotonic()))[0]:
            raise TimeoutError
        chunk = os.read(fd, count - len(data))
        if not chunk:
            raise OSError("USB disconnected")
        data.extend(chunk)
    return bytes(data)


def expect(fd, response, deadline):
    # All text responses are at least four bytes, except the success receipt.
    prefix = read(fd, min(4, len(response)), deadline)
    if not response.startswith(prefix) or prefix + read(fd, len(response) - len(prefix), deadline) != response:
        raise ValueError("Unexpected USB response")


def frame(challenge, role, peers, keys):
    body = b"KEY1" + challenge + struct.pack("<BII", role, *peers) + keys
    return body + struct.pack("<I", zlib.crc32(body))


def new_key(exclude=b""):
    while True:
        key = secrets.token_bytes(32)
        if key not in (bytes(32), b"\xff" * 32, exclude):
            return key


def provision(ports, mesh, report=print):
    if len(ports) not in (range(2, 5) if mesh else (2,)) or len(set(ports)) != len(ports):
        raise ValueError("Use a distinct USB port for each board")
    with ExitStack() as stack:
        devices = [stack.enter_context(open_port(path)) for path in ports]
        # Reject alternate paths to the same device node.
        if len({os.fstat(fd).st_rdev for fd in devices}) != len(devices):
            raise ValueError("Use a distinct USB port for each board")
        deadline = time.monotonic() + 5
        for fd in devices:
            write(fd, b"WP1\n", deadline)
        challenges = []
        for fd in devices:
            expect(fd, b"WP1!", deadline)
            challenges.append(read(fd, 16, deadline))
        if len(set(challenges)) != len(devices):
            raise ValueError("Repeated USB challenge")

        first = secrets.randbelow(0xffffffff) + 1
        second = secrets.randbelow(0xfffffffe) + 1
        if second >= first:
            second += 1
        peers = (first, second)
        pair = new_key()
        group = new_key(pair) if mesh else b""
        roles = (3, 4, 5, 5) if mesh else (1, 2)
        for fd, challenge, role in zip(devices, challenges, roles):
            write(fd, frame(challenge, role, peers, group if role == 5 else pair + group), deadline)
        for fd in devices:
            expect(fd, b"REVIEW\n", deadline)

        report("Check each role and select Confirm on every board.")
        deadline = time.monotonic() + 90
        for fd in devices:
            expect(fd, b"CONFIRM\n", deadline)

        deadline = time.monotonic() + 5
        for fd, challenge in zip(devices, challenges):
            write(fd, b"GO1\n" + challenge, deadline)
        saved = True
        labels = ("Board A", "Board B", "Relay 1", "Relay 2")
        for label, fd in zip(labels, devices):
            try:
                expect(fd, b"OK\n", deadline)
                report(f"{label} saved.")
            except (OSError, ValueError):
                report(f"{label} did not confirm a save.")
                saved = False
        return saved


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("chat", "mesh"))
    parser.add_argument("endpoint_a", metavar="PORT_A")
    parser.add_argument("endpoint_b", metavar="PORT_B")
    parser.add_argument("relays", metavar="RELAY_PORT", nargs="*")
    args = parser.parse_args()
    mesh = args.mode == "mesh"
    if (args.relays and not mesh) or len(args.relays) > 2:
        parser.error("Mesh supports up to two relay ports. Chat requires exactly two boards.")
    ports = [args.endpoint_a, args.endpoint_b, *args.relays]
    try:
        if provision(ports, mesh, lambda message: print(message, flush=True)):
            return 0
    except (OSError, ValueError, termios.error, KeyboardInterrupt):
        print("Pairing interrupted. Check the USB ports and board screens.", file=sys.stderr)
    print("Cancel any pending session and pair the entire group again with fresh keys.", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
