from __future__ import annotations

from datetime import datetime, timedelta
from threading import RLock

from gateway.protocol import Message


class SyncManager:
    def __init__(self, timeout_seconds: float = 3.0) -> None:
        self._lock = RLock()
        self._timeout = timeout_seconds
        self._next_id = 1
        self._state = "idle"
        self._request_id: str | None = None
        self._requested_at: datetime | None = None
        self._confirmed_at: datetime | None = None
        self._confirmed_device_time: str | None = None

    def request(self, now: datetime) -> str:
        with self._lock:
            request_id = f"sync-{self._next_id}"
            self._next_id += 1
            self._state = "queued"
            self._request_id = request_id
            self._requested_at = now
            self._confirmed_at = None
            self._confirmed_device_time = None
            return request_id

    def mark_sent(self, now: datetime) -> None:
        del now
        with self._lock:
            if self._state == "queued":
                self._state = "awaiting_ack"

    def mark_ack(self, now: datetime) -> None:
        del now
        with self._lock:
            if self._state in {"queued", "awaiting_ack"}:
                self._state = "pending"

    def accept_time(self, message: Message | None, now: datetime) -> None:
        with self._lock:
            if message is None or message.kind != "TIME":
                return
            if self._state not in {"queued", "awaiting_ack", "pending"}:
                return
            self._state = "confirmed" if message.ok else "rejected"
            self._confirmed_at = now
            if message.ok:
                self._confirmed_device_time = message.device_clock

    def snapshot(self, now: datetime) -> dict[str, object]:
        with self._lock:
            if (
                self._requested_at is not None
                and self._state in {"queued", "awaiting_ack", "pending"}
                and now - self._requested_at >= timedelta(seconds=self._timeout)
            ):
                self._state = "timeout"
            return {
                "state": self._state,
                "request_id": self._request_id,
                "requested_at": self._iso(self._requested_at),
                "confirmed_at": self._iso(self._confirmed_at),
                "confirmed_device_time": self._confirmed_device_time,
            }

    @staticmethod
    def _iso(value: datetime | None) -> str | None:
        return value.isoformat(timespec="seconds") if value else None
