import unittest
from datetime import datetime, timedelta

from gateway.state import TelemetryStore
from gateway.sync import SyncManager
from gateway.protocol import parse_line


class StoreTests(unittest.TestCase):
    def setUp(self):
        self.store = TelemetryStore()
        self.t0 = datetime(2026, 11, 28, 13, 2, 22)
        self.store.accept_line(
            "ENV,1,630,208,2026-11-28 13:02:22",
            received_at=self.t0,
        )

    def test_valid_sample_and_sequence(self):
        state = self.store.snapshot(now=self.t0)
        self.assertEqual(state["sample"]["seq"], 1)
        self.assertEqual(state["sample"]["humidity"], 63.0)
        self.assertEqual(state["sample"]["temperature"], 20.8)
        self.assertEqual(state["sensor"]["status"], "ok")
        self.assertFalse(state["quality"]["stale"])

    def test_error_preserves_value_and_marks_error(self):
        self.store.accept_line(
            "ERR,2,3,2026-11-28 13:02:24",
            received_at=self.t0 + timedelta(seconds=2),
        )
        state = self.store.snapshot(now=self.t0 + timedelta(seconds=2))
        self.assertEqual(state["sample"]["humidity"], 63.0)
        self.assertEqual(state["sensor"]["status"], "error")
        self.assertEqual(state["sensor"]["error_code"], 3)
        self.assertFalse(state["quality"]["stale"])

    def test_stale_after_seven_seconds(self):
        state = self.store.snapshot(now=self.t0 + timedelta(seconds=7.01))
        self.assertTrue(state["quality"]["stale"])
        self.assertGreater(state["quality"]["age_seconds"], 7)

    def test_history_is_capped_at_180(self):
        for sequence in range(2, 183):
            self.store.accept_line(
                f"ENV,{sequence},630,208,2026-11-28 13:02:22",
                received_at=self.t0 + timedelta(seconds=sequence),
            )
        state = self.store.snapshot(now=self.t0 + timedelta(seconds=182))
        self.assertEqual(len(state["history"]), 180)
        self.assertEqual(state["history"][-1]["seq"], 182)

    def test_disconnect_does_not_make_data_fresh(self):
        self.store.set_connected(False, self.t0 + timedelta(seconds=8))
        state = self.store.snapshot(now=self.t0 + timedelta(seconds=8))
        self.assertFalse(state["serial"]["connected"])
        self.assertTrue(state["quality"]["stale"])


class SyncTests(unittest.TestCase):
    def setUp(self):
        self.sync = SyncManager()
        self.t0 = datetime(2026, 11, 28, 13, 3, 0)

    def test_success_state_sequence(self):
        request_id = self.sync.request(self.t0)
        self.assertEqual(self.sync.snapshot(self.t0)["state"], "queued")
        self.sync.mark_sent(self.t0 + timedelta(milliseconds=10))
        self.assertEqual(
            self.sync.snapshot(self.t0)["state"], "awaiting_ack"
        )
        self.sync.mark_ack(self.t0 + timedelta(milliseconds=20))
        self.assertEqual(self.sync.snapshot(self.t0)["state"], "pending")
        message = parse_line("TIME,OK,2026-11-28 Saturday 13:03:00")
        self.sync.accept_time(message, self.t0 + timedelta(seconds=1))
        state = self.sync.snapshot(self.t0 + timedelta(seconds=1))
        self.assertEqual(state["state"], "confirmed")
        self.assertEqual(state["request_id"], request_id)
        self.assertEqual(
            state["confirmed_device_time"],
            "2026-11-28 Saturday 13:03:00",
        )

    def test_rejected(self):
        self.sync.request(self.t0)
        self.sync.mark_sent(self.t0)
        self.sync.mark_ack(self.t0)
        self.sync.accept_time(
            parse_line("TIME,ERR,INVALID"), self.t0 + timedelta(seconds=1)
        )
        self.assertEqual(
            self.sync.snapshot(self.t0 + timedelta(seconds=1))["state"],
            "rejected",
        )

    def test_timeout(self):
        self.sync.request(self.t0)
        state = self.sync.snapshot(self.t0 + timedelta(seconds=3.01))
        self.assertEqual(state["state"], "timeout")


if __name__ == "__main__":
    unittest.main()
