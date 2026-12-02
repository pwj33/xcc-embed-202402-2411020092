from __future__ import annotations

from collections import deque
from datetime import datetime
from threading import RLock

from gateway.protocol import parse_line


class TelemetryStore:
    def __init__(
        self,
        history_limit: int = 180,
        stale_seconds: float = 7.0,
        port: str | None = None,
    ) -> None:
        self._lock = RLock()
        self._history_limit = history_limit
        self._stale_seconds = stale_seconds
        self._port = port
        self._connected = False
        self._last_rx_at: datetime | None = None
        self._last_valid_at: datetime | None = None
        self._sample: dict[str, object] | None = None
        self._sensor_status = "unknown"
        self._error_code: int | None = None
        self._last_error_at: datetime | None = None
        self._history: deque[dict[str, object]] = deque(maxlen=history_limit)

    def set_connected(self, connected: bool, at: datetime) -> None:
        with self._lock:
            self._connected = connected
            if connected:
                self._last_rx_at = at

    def set_port(self, port: str) -> None:
        with self._lock:
            self._port = port

    def accept_line(
        self, text: str, received_at: datetime, simulation: bool = False
    ) -> None:
        message = parse_line(text)
        if message is None:
            return

        with self._lock:
            self._last_rx_at = received_at
            if message.kind == "ENV":
                assert message.sequence is not None
                assert message.humidity is not None
                assert message.temperature is not None
                self._sample = {
                    "seq": message.sequence,
                    "humidity": message.humidity,
                    "temperature": message.temperature,
                    "received_at": received_at.isoformat(timespec="seconds"),
                    "device_clock": message.device_clock,
                }
                self._last_valid_at = received_at
                self._sensor_status = "ok"
                self._error_code = None
                self._last_error_at = None
                self._history.append(
                    {
                        "seq": message.sequence,
                        "humidity": message.humidity,
                        "temperature": message.temperature,
                        "received_at": received_at.isoformat(timespec="seconds"),
                    }
                )
            elif message.kind == "ERR":
                self._sensor_status = "error"
                self._error_code = message.code
                self._last_error_at = received_at

    def snapshot(
        self,
        now: datetime,
        sync_state: dict[str, object] | None = None,
        simulation: bool = False,
    ) -> dict[str, object]:
        with self._lock:
            raw_age = (
                (now - self._last_valid_at).total_seconds()
                if self._last_valid_at is not None
                else None
            )
            age = round(raw_age, 2) if raw_age is not None else None
            stale = raw_age is None or raw_age > self._stale_seconds
            return {
                "serial": {
                    "connected": self._connected,
                    "port": self._port,
                    "last_rx_at": self._iso(self._last_rx_at),
                },
                "sample": dict(self._sample) if self._sample else None,
                "sensor": {
                    "status": self._sensor_status,
                    "error_code": self._error_code,
                    "last_error_at": self._iso(self._last_error_at),
                },
                "quality": {
                    "age_seconds": age,
                    "stale": stale,
                    "threshold_seconds": self._stale_seconds,
                },
                "history": list(self._history),
                "sync": sync_state
                or {
                    "state": "idle",
                    "request_id": None,
                    "requested_at": None,
                    "confirmed_at": None,
                    "confirmed_device_time": None,
                },
                "simulation": simulation,
            }

    @staticmethod
    def _iso(value: datetime | None) -> str | None:
        return value.isoformat(timespec="seconds") if value else None
