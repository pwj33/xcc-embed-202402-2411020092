from __future__ import annotations

from dataclasses import dataclass


@dataclass(frozen=True)
class Message:
    kind: str
    sequence: int | None = None
    humidity: float | None = None
    temperature: float | None = None
    device_clock: str = ""
    code: int | None = None
    ok: bool | None = None


def parse_line(text: str) -> Message | None:
    line = text.strip()
    if not line:
        return None

    if line.startswith("ENV,"):
        parts = line.split(",", 4)
        if len(parts) != 5:
            return None
        try:
            sequence = int(parts[1])
            humidity = int(parts[2]) / 10.0
            temperature = int(parts[3]) / 10.0
        except ValueError:
            return None
        return Message(
            kind="ENV",
            sequence=sequence,
            humidity=humidity,
            temperature=temperature,
            device_clock=parts[4],
        )

    if line.startswith("ERR,"):
        parts = line.split(",", 3)
        if len(parts) != 4:
            return None
        try:
            sequence = int(parts[1])
            code = int(parts[2])
        except ValueError:
            return None
        return Message(
            kind="ERR",
            sequence=sequence,
            code=code,
            device_clock=parts[3],
        )

    if line == "ACK,PROBE":
        return Message(kind="ACK_PROBE")
    if line == "ACK,TIME":
        return Message(kind="ACK_TIME")

    if line.startswith("TIME,"):
        parts = line.split(",", 2)
        if len(parts) != 3:
            return None
        if parts[1] == "OK":
            return Message(kind="TIME", ok=True, device_clock=parts[2])
        if parts[1] == "ERR":
            return Message(kind="TIME", ok=False)
    return None
