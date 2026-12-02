#!/usr/bin/env python3
"""Exercise the STM32 seven-byte UART clock protocol on a serial port."""

from __future__ import annotations

import argparse
import json
import time
from pathlib import Path

import serial


VALID = bytes.fromhex("1A 0B 1C 06 09 29 21")
CASES = (
    ("T2-valid", VALID, "2026-11-28 Saturday 09:41:33"),
    ("T3-bad-month", bytes.fromhex("1A 0D 1C 06 09 29 21"), "reject, keep clock"),
    ("T4-bad-day", bytes.fromhex("1A 02 1E 01 09 29 21"), "reject, keep clock"),
    ("T5-bad-weekday", bytes.fromhex("1A 0B 1C 00 09 29 21"), "reject, keep clock"),
)


def transmit(ser: serial.Serial, packet: bytes, previous: int | None,
             rows: list[dict[str, object]], name: str) -> int:
    ser.write(packet)
    ser.flush()
    ack = ser.read(7)
    if len(ack) != 7:
        raise RuntimeError(f"{name}: received {len(ack)} ACK bytes, expected 7")

    counts = list(ack)
    if previous is not None:
        expected = [(previous + index + 1) & 0xFF for index in range(7)]
        if counts != expected:
            raise RuntimeError(
                f"{name}: ACK sequence {counts} is not continuous from {previous}"
            )

    rows.append(
        {
            "name": name,
            "tx": packet.hex(" ").upper(),
            "ack": ack.hex(" ").upper(),
        }
    )
    print(f"{name:16} TX={packet.hex(' ').upper():20} ACK={ack.hex(' ').upper()}")
    return counts[-1]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="COM6")
    parser.add_argument("--repeat", type=int, default=0)
    parser.add_argument("--interval", type=float, default=0.2)
    parser.add_argument("--log", type=Path)
    args = parser.parse_args()

    if args.repeat < 0 or args.repeat > 100:
        parser.error("--repeat must be 0 through 100")
    if args.repeat and args.interval < 0.05:
        parser.error("--interval must be at least 0.05 seconds")

    rows: list[dict[str, object]] = []
    try:
        with serial.Serial(args.port, 115200, timeout=2) as ser:
            ser.reset_input_buffer()
            previous = None
            for name, packet, expectation in CASES:
                previous = transmit(ser, packet, previous, rows, name)
                print(f"                 expect: {expectation}")

            for index in range(args.repeat):
                previous = transmit(
                    ser, VALID, previous, rows, f"T8-{index + 1:02d}"
                )
                if index + 1 < args.repeat:
                    time.sleep(args.interval)
    except (OSError, serial.SerialException, RuntimeError) as exc:
        print(f"FAILED: {exc}")
        return 1

    print(f"PASS: {len(rows)} packets, {len(rows) * 7} ACK bytes")
    if args.log:
        args.log.parent.mkdir(parents=True, exist_ok=True)
        args.log.write_text(
            json.dumps(rows, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8",
        )
        print(f"log: {args.log.resolve()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
