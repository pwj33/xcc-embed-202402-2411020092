import json
import threading
import unittest
from datetime import datetime
from urllib.error import HTTPError
from urllib.request import Request, urlopen

from gateway.http_server import make_server
from gateway.state import TelemetryStore
from gateway.sync import SyncManager


class HttpTests(unittest.TestCase):
    def setUp(self):
        self.store = TelemetryStore(port="COM6")
        self.store.set_connected(True, datetime.now())
        self.sync = SyncManager()
        self.server = make_server(
            "127.0.0.1",
            0,
            self.store,
            self.sync,
            lambda: "req-1",
        )
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
        self.base = f"http://127.0.0.1:{self.server.server_port}"

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join(timeout=2)

    def test_state_json_has_no_store_header(self):
        with urlopen(self.base + "/api/state") as response:
            self.assertEqual(response.status, 200)
            self.assertEqual(response.headers["Cache-Control"], "no-store")
            body = json.loads(response.read())
            self.assertEqual(body["quality"]["threshold_seconds"], 7)
            self.assertFalse(body["simulation"])

    def test_sync_returns_202_not_confirmed(self):
        request = Request(self.base + "/api/sync", data=b"", method="POST")
        with urlopen(request) as response:
            body = json.loads(response.read())
            self.assertEqual(response.status, 202)
            self.assertEqual(body["request_id"], "req-1")
            self.assertEqual(body["state"], "queued")
            self.assertNotEqual(body["state"], "confirmed")

    def test_sync_is_unavailable_when_disconnected(self):
        self.store.set_connected(False, datetime.now())
        request = Request(self.base + "/api/sync", data=b"", method="POST")
        with self.assertRaises(HTTPError) as raised:
            urlopen(request)
        self.assertEqual(raised.exception.code, 503)

    def test_index_is_served(self):
        with urlopen(self.base + "/") as response:
            html = response.read().decode("utf-8")
            self.assertIn("ENV / STATION", html)

    def test_unknown_path_is_404(self):
        with self.assertRaises(HTTPError) as raised:
            urlopen(self.base + "/missing")
        self.assertEqual(raised.exception.code, 404)


if __name__ == "__main__":
    unittest.main()
