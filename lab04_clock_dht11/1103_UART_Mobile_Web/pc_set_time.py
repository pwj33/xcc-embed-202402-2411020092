#!/usr/bin/env python3
"""Send local time and wait for the STM32 TIME confirmation."""

from __future__ import annotations

import argparse
import datetime
import sys
import time
from typing import Callable

import serial
from serial.tools import list_ports

from gateway.protocol import Message, parse_line


class TimeSyncError(RuntimeError):
    """The device did not return a TIME result."""


def send_probe_and_packet(
    serial_port,
    now: datetime.datetime,
    packet: bytes | None = None,
) -> bytes:
    payload = b"\xFF" * 7 + (packet or make_packet(now))
    serial_port.write(payload)
    serial_port.flush()
    return payload


def sync_once(
    serial_port,
    now: datetime.datetime,
    packet: bytes | None = None,
    timeout: float = 3.0,
    on_line: Callable[[str, Message | None], None] | None = None,
) -> Message:
    send_probe_and_packet(serial_port, now, packet)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        raw = serial_port.readline()
        if not raw:
            continue
        text = raw.decode("utf-8", errors="replace").strip()
        if not text:
            continue
        message = parse_line(text)
        if on_line:
            on_line(text, message)
        if message is not None and message.kind == "TIME":
            return message
    raise TimeSyncError("no TIME result received within three seconds")


def make_packet(now: datetime.datetime) -> bytes:
    if not 2000 <= now.year <= 2099:
        raise ValueError("protocol supports years 2000 through 2099")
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


def parse_packet(text: str) -> bytes:
    compact = text.replace(" ", "").replace(",", "")
    try:
        packet = bytes.fromhex(compact)
    except ValueError as exc:
        raise ValueError("--packet must contain hexadecimal bytes") from exc
    if len(packet) != 7:
        raise ValueError(f"--packet has {len(packet)} bytes; exactly 7 are required")
    return packet


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Send local time using the course seven-byte protocol."
    )
    parser.add_argument("--port", help="serial port, for example COM6")
    parser.add_argument("--list", action="store_true", help="list serial ports")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--repeat", type=int, default=1)
    parser.add_argument("--interval", type=float, default=0.2)
    parser.add_argument("--packet", help="send an explicit seven-byte HEX packet")
    parser.add_argument("--log", help="write the TX/ACK rows to a JSON file")
    args = parser.parse_args()

    if args.list:
        for port in list_ports.comports():
            print(f"{port.device}\t{port.description}")
        return 0
    if not 1 <= args.repeat <= 100:
        parser.error("--repeat must be 1 through 100")
    if args.interval < 0.05:
        parser.error("--interval must be at least 0.05 seconds")
    if args.packet and args.repeat != 1:
        parser.error("--packet is intended for one packet; omit --repeat")

    try:
        explicit_packet = parse_packet(args.packet) if args.packet else None
    except ValueError as exc:
        parser.error(str(exc))

    if args.dry_run:
        print(f"local time: {datetime.datetime.now().isoformat(timespec='seconds')}")
        packet = explicit_packet or make_packet(datetime.datetime.now())
        print(f"PROBE: {'FF ' * 7}".strip())
        print(f"TIME : {packet.hex(' ').upper()}")
        return 0
    if not args.port:
        parser.error("--port is required unless --list or --dry-run is used")

    rows: list[dict[str, str]] = []
    try:
        with serial.Serial(args.port, 115200, timeout=0.2) as port:
            port.reset_input_buffer()
            for index in range(args.repeat):
                now = datetime.datetime.now()
                time_packet = explicit_packet or make_packet(now)

                def show_line(text: str, message: Message | None) -> None:
                    print(f"RX={text}")

                result = sync_once(
                    port,
                    now,
                    packet=time_packet,
                    on_line=show_line,
                )
                row = {
                    "tx": time_packet.hex(" ").upper(),
                    "result": "OK" if result.ok else "REJECTED",
                    "device_clock": result.device_clock,
                }
                rows.append(row)
                print(
                    f"{index + 1:02d}: TX={row['tx']} "
                    f"{row['result']} {row['device_clock']}"
                )
                if not result.ok:
                    raise TimeSyncError("device rejected the date/time packet")
                if index + 1 < args.repeat:
                    time.sleep(args.interval)
    except (
        OSError,
        serial.SerialException,
        TimeSyncError,
        RuntimeError,
        ValueError,
    ) as exc:
        print(f"time synchronization failed: {exc}", file=sys.stderr)
        return 1

    print("Device returned TIME,OK. Synchronization is confirmed by the device.")
    if args.log:
        from pathlib import Path

        log_path = Path(args.log)
        log_path.parent.mkdir(parents=True, exist_ok=True)
        import json

        log_path.write_text(json.dumps(rows, indent=2) + "\n", encoding="utf-8")
        print(f"log: {log_path.resolve()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
