from __future__ import annotations

import json
import mimetypes
from datetime import datetime
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Callable

from gateway.state import TelemetryStore
from gateway.sync import SyncManager


class GatewayHttpServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def __init__(
        self,
        address: tuple[str, int],
        store: TelemetryStore,
        sync: SyncManager,
        request_sync: Callable[[], str | None],
        static_dir: Path,
        simulation: bool = False,
    ) -> None:
        super().__init__(address, GatewayRequestHandler)
        self.store = store
        self.sync = sync
        self.request_sync = request_sync
        self.static_dir = static_dir
        self.simulation = simulation


class GatewayRequestHandler(BaseHTTPRequestHandler):
    server: GatewayHttpServer

    def do_GET(self) -> None:
        if self.path == "/api/state":
            now = datetime.now()
            state = self.server.store.snapshot(
                now=now,
                sync_state=self.server.sync.snapshot(now),
                simulation=self.server.simulation,
            )
            self._send_json(HTTPStatus.OK, state, no_store=True)
            return
        self._serve_static()

    def do_POST(self) -> None:
        if self.path != "/api/sync":
            self._send_json(
                HTTPStatus.NOT_FOUND,
                {"error": "not_found", "message": "unknown endpoint"},
                no_store=True,
            )
            return

        state = self.server.store.snapshot(now=datetime.now())
        if not state["serial"]["connected"]:
            self._send_json(
                HTTPStatus.SERVICE_UNAVAILABLE,
                {
                    "error": "device_disconnected",
                    "message": "serial device is not connected",
                },
                no_store=True,
            )
            return

        request_id = self.server.request_sync()
        if request_id is None:
            self._send_json(
                HTTPStatus.SERVICE_UNAVAILABLE,
                {
                    "error": "sync_unavailable",
                    "message": "sync request could not be queued",
                },
                no_store=True,
            )
            return
        self._send_json(
            HTTPStatus.ACCEPTED,
            {"request_id": request_id, "state": "queued"},
            no_store=True,
        )

    def _serve_static(self) -> None:
        relative = "index.html" if self.path in {"", "/"} else self.path.lstrip("/")
        if relative not in {"index.html", "style.css", "app.js"}:
            self._send_json(
                HTTPStatus.NOT_FOUND,
                {"error": "not_found", "message": "unknown path"},
                no_store=True,
            )
            return

        path = self.server.static_dir / relative
        if not path.is_file():
            self._send_json(
                HTTPStatus.NOT_FOUND,
                {"error": "not_found", "message": "static file missing"},
                no_store=True,
            )
            return

        content = path.read_bytes()
        content_type = mimetypes.guess_type(path.name)[0] or "application/octet-stream"
        self.send_response(HTTPStatus.OK)
        self.send_header("Content-Type", f"{content_type}; charset=utf-8")
        self.send_header("Content-Length", str(len(content)))
        self.send_header("Cache-Control", "no-cache")
        self.end_headers()
        self.wfile.write(content)

    def _send_json(
        self, status: HTTPStatus, payload: dict[str, object], no_store: bool
    ) -> None:
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        if no_store:
            self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)


def make_server(
    host: str,
    port: int,
    store: TelemetryStore,
    sync: SyncManager,
    request_sync: Callable[[], str | None],
    static_dir: Path | None = None,
    simulation: bool = False,
) -> GatewayHttpServer:
    directory = static_dir or (Path(__file__).resolve().parent / "static")
    return GatewayHttpServer(
        (host, port),
        store,
        sync,
        request_sync,
        directory,
        simulation,
    )
