from __future__ import annotations

from datetime import datetime, timedelta
from queue import Empty, Queue
from threading import Event, Thread
from typing import Callable

import serial

from gateway.protocol import parse_line
from gateway.state import TelemetryStore
from gateway.sync import SyncManager


def make_probe_packet() -> bytes:
    return b"\xFF" * 7


def make_time_packet(now: datetime) -> bytes:
    if not 2000 <= now.year <= 2099:
        raise ValueError("year must be between 2000 and 2099")
    return bytes(
        (
            now.year - 2000,
            now.month,
            now.day,
            now.isoweekday(),
            now.hour,
            now.minute,
            now.second,
        )
    )


class SerialWorker:
    def __init__(
        self,
        port: str,
        store: TelemetryStore,
        sync: SyncManager,
        serial_factory: Callable[[str], object] | None = None,
        reconnect_seconds: float = 2.0,
        now_fn: Callable[[], datetime] | None = None,
        poll_interval: float = 0.05,
    ) -> None:
        self.port = port
        self.store = store
        self.sync = sync
        self._factory = serial_factory or (
            lambda name: serial.Serial(name, 115200, timeout=0.2)
        )
        self._reconnect_seconds = reconnect_seconds
        self._now = now_fn or datetime.now
        self._poll_interval = poll_interval
        self._requests: Queue[datetime] = Queue()
        self._stop = Event()
        self._thread: Thread | None = None
        self._serial: object | None = None
        self._next_connect: datetime | None = None
        self.store.set_port(port)

    def start(self) -> None:
        if self._thread and self._thread.is_alive():
            return
        self._stop.clear()
        self._thread = Thread(target=self._run, name="uart-gateway", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        if self._thread:
            self._thread.join(timeout=2)
        self._close_serial()

    def request_sync(self, now: datetime) -> str:
        request_id = self.sync.request(now)
        self._requests.put(now)
        return request_id

    def poll(self, now: datetime | None = None) -> None:
        now = now or self._now()
        if not self._ensure_connection(now):
            self.sync.snapshot(now)
            return

        try:
            while True:
                raw = self._serial.readline()
                if not raw:
                    break
                text = raw.decode("utf-8", errors="replace")
                message = parse_line(text)
                self.store.accept_line(text, received_at=now)
                if message is not None:
                    if message.kind == "ACK_TIME":
                        self.sync.mark_ack(now)
                    elif message.kind == "TIME":
                        self.sync.accept_time(message, now)

            try:
                requested_at = self._requests.get_nowait()
            except Empty:
                requested_at = None
            if requested_at is not None:
                payload = make_probe_packet() + make_time_packet(requested_at)
                self._serial.write(payload)
                self._serial.flush()
                self.sync.mark_sent(now)
        except (serial.SerialException, OSError):
            self.store.set_connected(False, now)
            self._close_serial()
            self._next_connect = now + timedelta(seconds=self._reconnect_seconds)

        self.sync.snapshot(now)

    def _ensure_connection(self, now: datetime) -> bool:
        if self._serial is not None:
            return True
        if self._next_connect is not None and now < self._next_connect:
            return False
        try:
            self._serial = self._factory(self.port)
        except (serial.SerialException, OSError):
            self.store.set_connected(False, now)
            self._next_connect = now + timedelta(seconds=self._reconnect_seconds)
            return False
        self.store.set_connected(True, now)
        self._next_connect = None
        return True

    def _close_serial(self) -> None:
        if self._serial is not None:
            try:
                self._serial.close()
            except Exception:
                pass
            self._serial = None

    def _run(self) -> None:
        while not self._stop.is_set():
            self.poll(self._now())
            self._stop.wait(self._poll_interval)
