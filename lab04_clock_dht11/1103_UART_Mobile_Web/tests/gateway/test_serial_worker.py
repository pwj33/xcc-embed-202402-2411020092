import unittest
from datetime import datetime, timedelta

import serial

from gateway.serial_worker import SerialWorker, make_probe_packet, make_time_packet
from gateway.state import TelemetryStore
from gateway.sync import SyncManager


class FakeSerial:
    def __init__(self, lines=None):
        self.lines = list(lines or [])
        self.writes = []
        self.closed = False
        self.raise_on_read = False

    def readline(self):
        if self.raise_on_read:
            raise serial.SerialException("unplugged")
        if self.lines:
            return self.lines.pop(0)
        return b""

    def write(self, data):
        self.writes.append(data)
        return len(data)

    def flush(self):
        return None

    def close(self):
        self.closed = True


class PacketTests(unittest.TestCase):
    def test_probe_is_seven_ff(self):
        self.assertEqual(make_probe_packet(), b"\xFF" * 7)

    def test_time_packet(self):
        packet = make_time_packet(datetime(2026, 11, 28, 9, 41, 33))
        self.assertEqual(packet, bytes((26, 11, 28, 6, 9, 41, 33)))


class WorkerTests(unittest.TestCase):
    def setUp(self):
        self.t0 = datetime(2026, 11, 28, 13, 2, 22)
        self.store = TelemetryStore(port="COM6")
        self.sync = SyncManager()
        self.created = []

    def make_worker(self, serials, now=None):
        def factory(port):
            self.created.append(port)
            return serials[min(len(self.created) - 1, len(serials) - 1)]

        return SerialWorker(
            "COM6",
            self.store,
            self.sync,
            serial_factory=factory,
            reconnect_seconds=2.0,
            now_fn=now or (lambda: self.t0),
        )

    def test_env_line_reaches_store(self):
        fake = FakeSerial([b"ENV,1,630,208,2026-11-28 13:02:22\r\n"])
        worker = self.make_worker([fake])
        worker.poll(self.t0)
        state = self.store.snapshot(self.t0)
        self.assertTrue(state["serial"]["connected"])
        self.assertEqual(state["sample"]["humidity"], 63.0)

    def test_err_preserves_sample(self):
        fake = FakeSerial(
            [
                b"ENV,1,630,208,2026-11-28 13:02:22\r\n",
                b"ERR,2,3,2026-11-28 13:02:24\r\n",
            ]
        )
        worker = self.make_worker([fake])
        worker.poll(self.t0)
        state = self.store.snapshot(self.t0 + timedelta(seconds=2))
        self.assertEqual(state["sample"]["humidity"], 63.0)
        self.assertEqual(state["sensor"]["status"], "error")

    def test_sync_writes_probe_packet_and_flush(self):
        fake = FakeSerial()
        worker = self.make_worker([fake])
        sync_time = datetime(2026, 11, 28, 9, 41, 33)
        worker.poll(sync_time)
        request_id = worker.request_sync(sync_time)
        worker.poll(sync_time)
        self.assertTrue(request_id.startswith("sync-"))
        self.assertEqual(len(fake.writes), 1)
        self.assertEqual(
            fake.writes[0],
            b"\xFF" * 7 + bytes((26, 11, 28, 6, 9, 41, 33)),
        )
        self.assertEqual(
            self.sync.snapshot(sync_time)["state"], "awaiting_ack"
        )

    def test_ack_and_time_confirm(self):
        fake = FakeSerial()
        worker = self.make_worker([fake])
        worker.poll(self.t0)
        worker.request_sync(datetime(2026, 11, 28, 13, 3, 0))
        worker.poll(self.t0)
        fake.lines.extend(
            [
                b"ACK,TIME\r\n",
                b"TIME,OK,2026-11-28 Saturday 13:03:00\r\n",
            ]
        )
        worker.poll(self.t0)
        state = self.sync.snapshot(self.t0 + timedelta(seconds=1))
        self.assertEqual(state["state"], "confirmed")

    def test_disconnect_and_same_port_reconnect(self):
        broken = FakeSerial()
        broken.raise_on_read = True
        healthy = FakeSerial([b"ENV,1,630,208,2026-11-28 13:02:22\r\n"])
        worker = self.make_worker([broken, healthy])
        worker.poll(self.t0)
        self.assertFalse(self.store.snapshot(self.t0)["serial"]["connected"])

        worker.poll(self.t0 + timedelta(seconds=1))
        self.assertEqual(len(self.created), 1)
        worker.poll(self.t0 + timedelta(seconds=2.1))
        self.assertEqual(len(self.created), 2)
        self.assertEqual(self.created, ["COM6", "COM6"])
        self.assertTrue(self.store.snapshot(self.t0)["serial"]["connected"])


if __name__ == "__main__":
    unittest.main()
