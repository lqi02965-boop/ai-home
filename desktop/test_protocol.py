from pathlib import Path
import socket
import tempfile
import threading
import unittest
from unittest.mock import Mock

from protocol import MAGIC, VERSION, Mailbox, mailbox_address
from transport import OpenOCD

BASE = 0x20000100


class FakeMemory:
    def __init__(self, acknowledge=True):
        self.words = [0] * 32
        self.words[:3] = [MAGIC, VERSION, 128]
        self.words[4] = 100
        self.writes = []
        self.acknowledge = acknowledge

    def read(self, address, count):
        index = (address - BASE) // 4
        return self.words[index:index + count]

    def write(self, address, words):
        self.writes.append((address, words))
        index = (address - BASE) // 4
        self.words[index:index + len(words)] = words
        if index == 7 and self.acknowledge:
            self.words[5] = words[0]


class ProtocolTests(unittest.TestCase):
    def setUp(self):
        self.memory = FakeMemory()
        self.mailbox = Mailbox(self.memory, BASE)

    def test_state_and_sensor_age_wrap(self):
        self.memory.words[22] = 0xFFFFFFF0
        self.assertAlmostEqual(self.mailbox.read().sensor_age, 0.116)

    def test_command_arguments_before_commit(self):
        state = self.mailbox.command(1, 3, 1)
        self.assertEqual(self.memory.writes, [(BASE + 32, [1, 3, 1]), (BASE + 28, [1])])
        self.assertEqual(state.words[5], 1)

    def test_all_gui_opcodes(self):
        for args in [(0, 0, 0), (1, 0, 0), (2, 1, 30), (2, 0, 0),
                     (7, 1, 0), (7, 0, 0), (4, 0, 0), (4, 1, 0),
                     (4, 2, 0), (5, 0, 0), (6, 0, 0), (8, 500, 480), (9, 1, 0),
                     (10, 10, 0), (10, 50, 0), (10, 100, 0)]:
            self.mailbox.command(*args)

    def test_invalid_commands_never_write(self):
        for args in [(1, 4, 1), (1, 0, 2), (2, 0, 101), (3, -1, 0),
                     (3, 90, 0), (7, 2, 0), (7, 1, 1),
                     (8, 99, 500), (8, 500, 1001), (9, 0, 0),
                     (10, 0, 0), (10, 9, 0), (10, 101, 0), (10, 50, 1),
                     (4, 3, 0), (99, 0, 0), (2, 1, "100")]:
            with self.assertRaises(ValueError):
                self.mailbox.command(*args)
        self.assertEqual(self.memory.writes, [])

    def test_pending_command_not_overwritten(self):
        self.memory.words[7] = 5
        with self.assertRaisesRegex(RuntimeError, "未确认"):
            self.mailbox.command(1, 0, 1)
        self.assertEqual(self.memory.writes, [])

    def test_timeout_is_not_retried(self):
        self.memory.acknowledge = False
        with self.assertRaises(TimeoutError):
            self.mailbox.command(1, 0, 1, timeout=0.06)
        self.assertEqual(len(self.memory.writes), 2)

    def test_rejected_command(self):
        self.memory.words[6] = 2
        with self.assertRaisesRegex(RuntimeError, "错误码 2"):
            self.mailbox.command(1, 0, 1)

    def test_wrong_firmware_is_read_only(self):
        self.memory.words[0] = 0
        with self.assertRaisesRegex(RuntimeError, "固件/地址不匹配"):
            self.mailbox.command(5)
        self.assertEqual(self.memory.writes, [])

    def test_old_servo_protocol_rejected(self):
        for old in (1, 2, 3):
            self.memory.words[1] = old
            with self.assertRaisesRegex(RuntimeError, "固件/地址不匹配"):
                self.mailbox.command(7, 1)
        self.assertEqual(self.memory.writes, [])

    def test_sequence_wrap(self):
        self.memory.words[5] = self.memory.words[7] = 0xFFFFFFFF
        self.assertEqual(self.mailbox.command(0).words[5], 0)

    def test_heartbeat_is_separate_from_command(self):
        self.mailbox.heartbeat(0x100000001)
        self.assertEqual(self.memory.writes, [(BASE + 92, [1])])

    def test_map_bounds_and_symbol(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "build.map"
            path.write_text(" g_desktop_mailbox 0x20000100 Data 128 desktop_control.o\n")
            self.assertEqual(mailbox_address(path), BASE)
            for text in ["old build", " g_desktop_mailbox 0x08000000 Data 128 x\n",
                         " g_desktop_mailbox 0x20004ff0 Data 128 x\n"]:
                path.write_text(text)
                with self.assertRaises(ValueError):
                    mailbox_address(path)

    def test_real_build_map(self):
        path = Path(__file__).resolve().parent.parent / "firmware/Project/Listings/stm32_driver.map"
        self.assertGreaterEqual(mailbox_address(path), 0x20000000)

    def test_rpc_framing_and_fragmented_response(self):
        client, server = socket.socketpair()
        transport = OpenOCD("unused")
        transport.sock = client
        transport.process = Mock()
        transport.process.poll.return_value = None
        received = []
        def responder():
            data = b""
            while not data.endswith(b"\x1a"):
                data += server.recv(2048)
            received.append(data)
            server.sendall(b"OK:0x1 ")
            server.sendall(b"0x2\x1a")
        thread = threading.Thread(target=responder)
        thread.start()
        try:
            self.assertEqual(transport.read(BASE, 2), [1, 2])
            thread.join(1)
            self.assertIn(b"read_memory 0x20000100 32 2", received[0])
        finally:
            client.close()
            server.close()


if __name__ == "__main__":
    unittest.main()
