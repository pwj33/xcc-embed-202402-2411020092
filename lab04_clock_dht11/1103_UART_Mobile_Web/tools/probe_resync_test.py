#!/usr/bin/env python3
"""Verify 0xFF boundary recovery after controlled 1-6 byte misalignment."""

from __future__ import annotations

import argparse
import json
import sys
import time
from datetime import datetime
from pathlib import Path

import serial

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from gateway.protocol import parse_line


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="COM6")
    parser.add_argument("--log", default="tests/hardware/probe_resync.json")
    args = parser.parse_args()

    rows = []
    with serial.Serial(args.port, 115200, timeout=0.2) as port:
        for misalignment in range(1, 7):
            now = datetime.now()
            packet = bytes(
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
            port.reset_input_buffer()
            port.write(b"\x55" * misalignment + b"\xFF" * 7 + packet)
            port.flush()

            deadline = time.monotonic() + 3
            received = []
            result = None
            while time.monotonic() < deadline:
                raw = port.readline()
                if not raw:
                    continue
                text = raw.decode("utf-8", errors="replace").strip()
                if not text:
                    continue
                received.append(text)
                message = parse_line(text)
                if message is not None and message.kind == "TIME":
                    result = message
                    break
            if result is None or not result.ok:
                raise RuntimeError(
                    f"misalignment {misalignment} did not recover: {received}"
                )
            rows.append(
                {
                    "misalignment": misalignment,
                    "tx": packet.hex(" ").upper(),
                    "messages": received,
                }
            )
            print(f"{misalignment} bytes: PASS via {received}")

    path = Path(args.log)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(rows, indent=2) + "\n", encoding="utf-8")
    print(f"All 1-6 byte misalignments recovered. log: {path.resolve()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
