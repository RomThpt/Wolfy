"""Foreground USB bridge for a single owner-configured Home profile."""

import argparse
import fcntl
import json
import os
import re
import secrets
import stat
import sys
import termios
import time
import tty

from profiles import create_profile


class Bridge:
    def __init__(self, config):
        self.adapter = create_profile(config)
        self.profile = {"home": "H", "zigbee": "Z", "thread": "T"}[config["profile"]]
        self.key = None
        self.expires = 0

    def reply(self, line):
        match = re.fullmatch(rb"WH1 ([0-9a-f]{8}) (READ|ON|OFF) ([0-9a-f]{8})\n", line)
        if not match:
            return None
        seq, command, key = (part.decode("ascii") for part in match.groups())
        # A write needs a recent result from this process. Consume it before
        # dispatch, so a duplicate line cannot repeat a command.
        valid = self.key == key and time.monotonic() < self.expires
        self.key = None
        try:
            if command == "READ" and key == "00000000":
                lamp, sensor = self.adapter.read()
            elif command in ("ON", "OFF") and valid:
                lamp, sensor = self.adapter.set_power(command == "ON")
            else:
                raise ValueError("Read again")
        except (ValueError, OSError):
            lamp, sensor = "NA", "NA"
        if not isinstance(sensor, str) or not re.fullmatch(r"[ -~]{1,16}", sensor):
            sensor = "NA"
        state = {"ON": "1", "OFF": "0"}.get(lamp, "-")
        if state != "-":
            self.key = f"{secrets.randbelow(0xffffffff) + 1:08x}"
            self.expires = time.monotonic() + 10
        return f"WH1 {seq} {self.key or '00000000'} {self.profile} {state} {sensor}\n".encode("ascii")


def load_config(path):
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, encoding="utf-8") as file:
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or info.st_mode & 0o077:
            raise ValueError("Use a private configuration file")
        config = json.load(file)
        if not isinstance(config, dict):
            raise ValueError("Expected a profile")
        return config


def serve(port, bridge):
    with open(port, "r+b", buffering=0) as usb:
        fd = usb.fileno()
        original = termios.tcgetattr(fd)
        fcntl.ioctl(fd, termios.TIOCEXCL)
        try:
            tty.setraw(fd)
            attrs = termios.tcgetattr(fd)
            attrs[4] = attrs[5] = termios.B115200
            termios.tcsetattr(fd, termios.TCSAFLUSH, attrs)
            print("Home bridge ready. Select Read on Wolfy. Ctrl-C to stop.", flush=True)
            while True:
                line = usb.readline(64)
                if not line:
                    raise OSError("USB disconnected")
                if not line.endswith(b"\n"):
                    raise ValueError("Invalid USB frame")
                response = bridge.reply(line)
                if response and usb.write(response) != len(response):
                    raise OSError("Short USB write")
        finally:
            termios.tcsetattr(fd, termios.TCSANOW, original)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", required=True)
    parser.add_argument("--port", required=True)
    args = parser.parse_args()
    try:
        serve(args.port, Bridge(load_config(args.config)))
    except KeyboardInterrupt:
        return 0
    except (OSError, termios.error, TypeError, ValueError, ImportError, KeyError, AttributeError):
        print("Bridge unavailable. Check USB, profile, private file permissions and hub setup.",
              file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
