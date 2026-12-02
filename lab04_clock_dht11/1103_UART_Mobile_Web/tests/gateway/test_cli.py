import unittest
from datetime import datetime

from pc_set_time import sync_once


class FakeSerial:
    def __init__(self, lines):
        self.lines = list(lines)
        self.writes = []

    def write(self, data):
        self.writes.append(data)
        return len(data)

    def flush(self):
        return None

    def reset_input_buffer(self):
        return None

    def readline(self):
        return self.lines.pop(0) if self.lines else b""


class CliTests(unittest.TestCase):
    def test_sync_waits_for_time_ok_text_result(self):
        fake = FakeSerial(
            [
                b"ACK,PROBE\r\n",
                b"ACK,TIME\r\n",
                b"TIME,OK,2026-11-28 Saturday 09:41:33\r\n",
            ]
        )
        result = sync_once(fake, datetime(2026, 11, 28, 9, 41, 33))
        self.assertEqual(
            fake.writes[0],
            b"\xFF" * 7 + bytes((26, 11, 28, 6, 9, 41, 33)),
        )
        self.assertTrue(result.ok)
        self.assertEqual(
            result.device_clock, "2026-11-28 Saturday 09:41:33"
        )

    def test_sync_returns_rejected_time(self):
        fake = FakeSerial([b"ACK,TIME\r\n", b"TIME,ERR,INVALID\r\n"])
        result = sync_once(fake, datetime(2026, 11, 28, 9, 41, 33))
        self.assertFalse(result.ok)


if __name__ == "__main__":
    unittest.main()
