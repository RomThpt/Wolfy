import os
import pty
import select
import struct
import time
import unittest
import zlib
from concurrent.futures import ThreadPoolExecutor

import pair


class PairTest(unittest.TestCase):
    def ports(self, count):
        masters, paths = [], []
        for _ in range(count):
            master, slave = pty.openpty()
            self.addCleanup(os.close, master)
            self.addCleanup(os.close, slave)
            masters.append(master)
            paths.append(os.ttyname(slave))
        return masters, paths

    def exchange(self, master, roles, cancel=False):
        deadline = time.monotonic() + 5
        challenges = [bytes((i + 1,)) * 16 for i in range(len(master))]
        for fd, challenge in zip(master, challenges):
            self.assertEqual(pair.read(fd, 4, deadline), b"WP1\n")
            pair.write(fd, b"WP1!" + challenge, deadline)

        addresses, pair_keys, mesh_keys = [], [], []
        for fd, challenge, role in zip(master, challenges, roles):
            size = 97 if role in (3, 4) else 65
            frame = pair.read(fd, size, deadline)
            self.assertTrue(frame.startswith(b"KEY1" + challenge))
            self.assertEqual(zlib.crc32(frame[:-4]), struct.unpack("<I", frame[-4:])[0])
            actual_role, first, second = struct.unpack_from("<BII", frame, 20)
            self.assertEqual(actual_role, role)
            self.assertTrue(first and second and first != second)
            addresses.append((first, second))
            if role != 5:
                pair_keys.append(frame[29:61])
            if role >= 3:
                mesh_keys.append(frame[-36:-4])
            pair.write(fd, b"REVIEW\n", deadline)

        self.assertEqual(len(set(addresses)), 1)
        self.assertEqual(len(set(pair_keys)), 1)
        self.assertEqual(len(set(mesh_keys)), int(roles[0] == 3))
        self.assertFalse(set(pair_keys) & set(mesh_keys))

        # Wait for the owner's last confirmation before any device can write.
        for fd in master[:-1]:
            pair.write(fd, b"CONFIRM\n", deadline)
        self.assertFalse(select.select(master, [], [], 0.1)[0])
        if cancel:
            pair.write(master[-1], b"ERR\n", deadline)
            self.assertFalse(select.select(master, [], [], 0.1)[0])
            return None

        pair.write(master[-1], b"CONFIRM\n", deadline)
        for fd, challenge in zip(master, challenges):
            self.assertTrue(pair.read(fd, 20, deadline) == b"GO1\n" + challenge)
            pair.write(fd, b"OK\n", deadline)
        return addresses[0], pair_keys[0], mesh_keys[0] if mesh_keys else b""

    def run_pair(self, roles, cancel=False):
        masters, paths = self.ports(len(roles))
        output = []
        with ThreadPoolExecutor() as threads:
            device = threads.submit(self.exchange, masters, roles, cancel)
            if cancel:
                with self.assertRaises(ValueError):
                    pair.provision(paths, roles[0] == 3, output.append)
            else:
                self.assertTrue(pair.provision(paths, roles[0] == 3, output.append))
            result = device.result(timeout=6)
        self.assertEqual(output[0], "Check each role and select Confirm on every board.")
        self.assertEqual(len(output), 1 if cancel else 1 + len(roles))
        return result

    def test_chat_and_new_keys_for_every_mesh_run(self):
        chat = self.run_pair((1, 2))
        mesh = self.run_pair((3, 4, 5, 5))
        next_mesh = self.run_pair((3, 4, 5))
        self.assertTrue(len({chat[1], mesh[1], next_mesh[1]}) == 3)
        self.assertTrue(mesh[2] != next_mesh[2])

    def test_cancel_before_commit(self):
        self.run_pair((1, 2), cancel=True)

    def test_distinct_endpoints_are_required(self):
        for ports, mesh in ((["A"], True), (["A", "A"], True), (["A", "B", "C"], False)):
            with self.assertRaises(ValueError):
                pair.provision(ports, mesh)


if __name__ == "__main__":
    unittest.main()
