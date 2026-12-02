import unittest
from datetime import datetime, timedelta

from gateway.simulator import SimulationWorker
from gateway.state import TelemetryStore
from gateway.sync import SyncManager


class SimulationTests(unittest.TestCase):
    def setUp(self):
        self.t0 = datetime(2026, 11, 28, 13, 0, 0)
        self.store = TelemetryStore(port="SIM")
        self.sync = SyncManager()
        self.worker = SimulationWorker(self.store, self.sync)

    def test_tick_creates_deterministic_real_shape_sample(self):
        self.worker.tick(self.t0)
        state = self.store.snapshot(self.t0, simulation=True)
        self.assertTrue(state["serial"]["connected"])
        self.assertEqual(state["sample"]["seq"], 1)
        self.assertEqual(state["sample"]["humidity"], 50.0)
        self.assertEqual(state["sample"]["temperature"], 20.0)
        self.assertTrue(state["simulation"])
        self.worker.tick(self.t0 + timedelta(seconds=1))
        state = self.store.snapshot(
            self.t0 + timedelta(seconds=1), simulation=True
        )
        self.assertEqual(state["sample"]["humidity"], 50.7)
        self.assertEqual(state["sample"]["temperature"], 21.3)

    def test_sync_is_confirmed_only_after_simulated_time_result(self):
        request_id = self.worker.request_sync(self.t0)
        self.assertEqual(
            self.sync.snapshot(self.t0)["state"], "queued"
        )
        self.worker.tick(self.t0)
        self.assertEqual(
            self.sync.snapshot(self.t0)["state"], "awaiting_ack"
        )
        self.worker.tick(self.t0 + timedelta(milliseconds=250))
        self.assertEqual(
            self.sync.snapshot(self.t0 + timedelta(milliseconds=250))["state"],
            "pending",
        )
        self.worker.tick(self.t0 + timedelta(milliseconds=600))
        state = self.sync.snapshot(self.t0 + timedelta(milliseconds=600))
        self.assertEqual(state["state"], "confirmed")
        self.assertEqual(state["request_id"], request_id)


if __name__ == "__main__":
    unittest.main()
