import unittest

from gateway.protocol import parse_line


class ProtocolTests(unittest.TestCase):
    def test_env_line(self):
        message = parse_line("ENV,42,630,208,2026-11-28 13:02:22\r\n")
        self.assertEqual(message.kind, "ENV")
        self.assertEqual(message.sequence, 42)
        self.assertEqual(message.humidity, 63.0)
        self.assertEqual(message.temperature, 20.8)
        self.assertEqual(message.device_clock, "2026-11-28 13:02:22")

    def test_negative_temperature(self):
        message = parse_line("ENV,7,455,-124,2026-11-28 13:02:22")
        self.assertEqual(message.humidity, 45.5)
        self.assertEqual(message.temperature, -12.4)

    def test_err_ack_and_time_lines(self):
        error = parse_line("ERR,43,3,2026-11-28 13:02:24")
        self.assertEqual((error.kind, error.sequence, error.code), ("ERR", 43, 3))
        self.assertEqual(parse_line("ACK,PROBE").kind, "ACK_PROBE")
        self.assertEqual(parse_line("ACK,TIME").kind, "ACK_TIME")

        success = parse_line("TIME,OK,2026-11-28 Saturday 13:03:00")
        self.assertEqual(success.kind, "TIME")
        self.assertTrue(success.ok)
        self.assertEqual(success.device_clock, "2026-11-28 Saturday 13:03:00")

        rejected = parse_line("TIME,ERR,INVALID")
        self.assertEqual(rejected.kind, "TIME")
        self.assertFalse(rejected.ok)
        self.assertEqual(rejected.device_clock, "")

    def test_unknown_and_malformed_lines_are_ignored(self):
        self.assertIsNone(parse_line("hello"))
        self.assertIsNone(parse_line("ENV,1,2"))
        self.assertIsNone(parse_line("ERR,1,nope,clock"))
        self.assertIsNone(parse_line("TIME,MAYBE,xx"))
        self.assertIsNone(parse_line(""))


if __name__ == "__main__":
    unittest.main()
