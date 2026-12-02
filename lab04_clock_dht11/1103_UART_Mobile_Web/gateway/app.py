from __future__ import annotations

import argparse
from datetime import datetime

from gateway.http_server import make_server
from gateway.serial_worker import SerialWorker
from gateway.simulator import SimulationWorker
from gateway.state import TelemetryStore
from gateway.sync import SyncManager


def main() -> int:
    parser = argparse.ArgumentParser(description="UART DHT11 local web gateway")
    parser.add_argument("--port", default="COM6", help="serial port")
    parser.add_argument("--http-port", type=int)
    parser.add_argument("--bind", default="0.0.0.0")
    parser.add_argument("--simulate", action="store_true")
    args = parser.parse_args()

    http_port = args.http_port or (8766 if args.simulate else 8765)
    store = TelemetryStore(port="SIM" if args.simulate else args.port)
    sync = SyncManager()
    worker = (
        SimulationWorker(store, sync)
        if args.simulate
        else SerialWorker(args.port, store, sync)
    )
    server = make_server(
        args.bind,
        http_port,
        store,
        sync,
        lambda: worker.request_sync(datetime.now()),
        simulation=args.simulate,
    )
    worker.start()
    print(f"Gateway: http://{args.bind}:{server.server_port}")
    print(f"Serial:  {args.port}, 115200 8N1")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.shutdown()
        server.server_close()
        worker.stop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
