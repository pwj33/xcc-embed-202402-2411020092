from __future__ import annotations

from datetime import datetime
from threading import Event, Thread
from typing import Callable

from gateway.protocol import parse_line
from gateway.state import TelemetryStore
from gateway.sync import SyncManager


class SimulationWorker:
    def __init__(
        self,
        store: TelemetryStore,
        sync: SyncManager,
        now_fn: Callable[[], datetime] | None = None,
        interval_seconds: float = 1.0,
    ) -> None:
        self.store = store
        self.sync = sync
        self._now = now_fn or datetime.now
        self._interval = interval_seconds
        self._sequence = 0
        self._requested_at: datetime | None = None
        self._stop = Event()
        self._thread: Thread | None = None

    def start(self) -> None:
        if self._thread and self._thread.is_alive():
            return
        self._stop.clear()
        self._thread = Thread(target=self._run, name="simulation", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        if self._thread:
            self._thread.join(timeout=2)

    def request_sync(self, now: datetime) -> str:
        self._requested_at = now
        return self.sync.request(now)

    def tick(self, now: datetime) -> None:
        self.store.set_connected(True, now)
        self._advance_sync(now)

        self._sequence += 1
        humidity = 500 + ((self._sequence - 1) * 7) % 151
        temperature = 200 + ((self._sequence - 1) * 13) % 61
        clock = now.strftime("%Y-%m-%d %H:%M:%S")
        self.store.accept_line(
            f"ENV,{self._sequence},{humidity},{temperature},{clock}",
            received_at=now,
            simulation=True,
        )

    def _advance_sync(self, now: datetime) -> None:
        if self._requested_at is None:
            return
        elapsed = (now - self._requested_at).total_seconds()
        state = self.sync.snapshot(now)["state"]
        if state == "queued":
            self.sync.mark_sent(now)
            state = "awaiting_ack"
        if elapsed >= 0.2 and state == "awaiting_ack":
            self.sync.mark_ack(now)
            state = "pending"
        if elapsed >= 0.5 and state == "pending":
            weekdays = (
                "Monday",
                "Tuesday",
                "Wednesday",
                "Thursday",
                "Friday",
                "Saturday",
                "Sunday",
            )
            device_time = (
                now.strftime("%Y-%m-%d ")
                + weekdays[now.isoweekday() - 1]
                + now.strftime(" %H:%M:%S")
            )
            self.sync.accept_time(
                parse_line(f"TIME,OK,{device_time}"),
                now,
            )
            self._requested_at = None

    def _run(self) -> None:
        while not self._stop.is_set():
            self.tick(self._now())
            self._stop.wait(self._interval)
