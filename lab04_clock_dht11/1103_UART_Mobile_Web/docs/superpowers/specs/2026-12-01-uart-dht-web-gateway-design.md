# UART DHT11 Web Gateway Design

## Goal

Extend the validated UART clock and DHT11 lab into a computer-hosted telemetry
system. The STM32 continues all local clock, LCD, seven-segment, button, and
sensor work while USART1 publishes line-oriented telemetry. A Python gateway
owns the serial port, caches the latest valid sample and up to 180 samples, and
serves the same responsive page at port 8765 to a computer browser and a phone
on the same hotspot network.

No firmware Wi-Fi or random sensor values are introduced. The gateway never
opens the serial port for an HTTP page request and never triggers a sensor
sample on demand.

## Project and Route

- New working project: `D:\stm32Project\UartDhtWebLab`
- Preserved source project: `D:\stm32Project\UartDhtLab_Submission`
- Firmware route: STM32CubeMX configuration plus Keil MDK, ARM Compiler 6,
  C99, MicroLIB.
- Gateway runtime: Python 3.12 plus pyserial; all HTTP behavior uses Python's
  standard library.
- Browser app: vanilla HTML, CSS, JavaScript, SVG, and Canvas. No external CDN
  or chart library is required.

## Firmware Message Protocol

USART1 remains 115200, 8N1, no flow control. Uplink messages are ASCII lines
terminated by CRLF.

### ENV

```text
ENV,<sequence>,<humidity_tenths>,<temperature_tenths>,<device_clock>\r\n
```

Example:

```text
ENV,42,630,208,2026-11-28 13:02:22\r\n
```

`humidity_tenths=630` means 63.0 %RH. `temperature_tenths=208` means 20.8 °C.
The sequence increases for each successful DHT sample. `device_clock` is the
LCD software clock at sample completion and does not represent the computer's
receive time.

### ERR

```text
ERR,<sequence>,<error_code>,<device_clock>\r\n
```

Error codes are the existing DHT status values:

- 1: timeout or too few pulses.
- 2: invalid high-pulse width.
- 3: checksum failure.

An ERR does not overwrite the latest valid ENV in the gateway.

### ACK

```text
ACK,PROBE\r\n
ACK,TIME\r\n
```

`ACK,PROBE` reports recognition of the boundary probe. `ACK,TIME` reports that
a complete time packet has entered legality checking. ACK is not final success.

### TIME

```text
TIME,OK,2026-11-28 Saturday 13:03:00\r\n
TIME,ERR,INVALID\r\n
```

Only `TIME,OK` confirms a successful clock update. A malformed or illegal
seven-byte packet produces `TIME,ERR,INVALID` and does not change the clock.

## Seven-Byte Downlink and Boundary Recovery

The existing packet remains:

```text
year-2000, month, day, weekday, hour, minute, second
```

It has no header or checksum. The gateway request path is:

1. Take the computer's local date and time.
2. Send seven `0xFF` probe bytes while briefly holding the serial write lock.
3. Send the seven real clock bytes.
4. Return HTTP 202 to the browser with a request ID.
5. Wait for `ACK,TIME`, then `TIME,OK` or `TIME,ERR`.
6. Mark the request confirmed, rejected, or timed out.

The firmware resets its packet buffer on `0xFF`. `0xFF` is unambiguous because
a valid packet's first byte is the year offset and therefore must be 0 through
99. At most one `ACK,PROBE` is emitted per probe burst.

This recovery is only for detectably misaligned test data and gateway sends.
Arbitrary malformed serial input is not a reliability protocol.

## Firmware Responsibilities

- Keep TIM6 software clock, TIM7 scan, PE0/PE1/PE2 adjustments, LCD and DHT11
  behavior.
- Receive bytes only in USART1 interrupt and place them in the existing queue.
- Process one queued byte per main-loop iteration.
- Detect `0xFF` probe boundaries and reset the seven-byte parser.
- Validate a complete seven-byte packet before committing all fields.
- Emit text acknowledgements and time results.
- Detect each new completed DHT attempt by changes in
  `successes + failures`; emit one ENV on success or one ERR on failure.
- Send telemetry only from main-loop context.
- Never stop or delay local clock/sensor/display work because the computer is
  absent.

Telemetry transmit may be short blocking at 115200 baud. The application must
not call HAL transmit from an interrupt callback.

## Gateway Architecture

One Python process starts:

- A serial reader/writer thread.
- A synchronization request queue.
- A thread-safe state store.
- A `ThreadingHTTPServer` bound to `0.0.0.0:8765`.

The serial thread opens the requested port, reads complete CRLF lines, parses
ENV/ERR/ACK/TIME, and updates shared state under a lock. On serial error it
marks the device disconnected, closes and reopens the same port every two
seconds. A changed COM name requires restarting the gateway with the new
`--port`.

The state store includes:

- serial connected/disconnected and last receive time;
- latest valid sample with computer receive timestamp;
- sensor status and last error;
- history deque capped at 180 valid samples;
- current synchronization request state;
- monotonic and wall-clock representation for data age.

History is in memory and is cleared when the gateway restarts.

## HTTP API

### GET /

Returns the embedded responsive page.

### GET /api/state

Returns JSON with no-store cache headers. It includes:

```json
{
  "serial": {"connected": true, "port": "COM6", "last_rx_at": "..."},
  "sample": {
    "seq": 42,
    "humidity": 63.0,
    "temperature": 20.8,
    "received_at": "...",
    "device_clock": "2026-11-28 13:02:22"
  },
  "sensor": {"status": "ok", "error_code": null, "last_error_at": null},
  "quality": {"age_seconds": 1.2, "stale": false, "threshold_seconds": 7},
  "history": [{"received_at": "...", "humidity": 63.0, "temperature": 20.8}],
  "sync": {"state": "idle", "request_id": null, "confirmed_at": null}
}
```

Disconnected or stale data must never be represented as normal. Missing data
is `null`, not zero or a generated value.

### POST /api/sync

Creates a synchronization request from the computer's local clock. Returns
HTTP 202 and a request ID when queued. HTTP 202 is explicitly not success.
Subsequent `/api/state` responses move through:

```text
queued -> awaiting_ack -> pending -> confirmed
                                  -> rejected
                                  -> timeout
```

The serial thread correlates the next ACK/TIME lines with the newest pending
request. Timeout is three seconds.

## UI

The page follows the supplied reference screenshots:

- dark navy technical background;
- mint temperature and blue humidity accents;
- large primary readings;
- independent-scale sparklines and a 180-sample trend chart;
- min/max values from cached history;
- connection, sensor, freshness and sequence status;
- computer receive time shown separately from device software clock;
- calibration button and last confirmed time.

The browser polls `/api/state` every second with cache disabled. JavaScript
must:

- keep displaying the last valid values while showing sensor error/stale;
- show a disconnected state instead of a normal state;
- show queued/pending separately from confirmed after HTTP 202;
- tolerate `/api/state` failures and show service unavailable;
- resize charts for computer and phone viewports;
- never fabricate data when the gateway is unavailable.

## Network Ports

- 8765: actual PC gateway page and JSON API for this USB route.
- 8766: optional local simulator used only to test UI states. The page carries
  a visible "SIMULATION" marker and simulator results are never recorded as
  hardware acceptance.
- 9000: retained as the documented ESP direct-Wi-Fi reference port. The
  current route has no ESP and does not open port 9000.

Computer IP ownership depends on the selected hotspot:

- `127.0.0.1` is the computer loopback and is computer-only.
- A Windows hotspot commonly gives the computer `192.168.137.1`.
- A phone hotspot instead gives the computer an address assigned by the phone.
- An ESP reference address belongs to the ESP, not to the STM32 or computer.

The report must record the actual adapter, IP, port, and hotspot method tested.

## Failure and Freshness Rules

- Valid ENV updates sample, sequence, receive time, sensor OK, and history.
- ERR updates only sensor error metadata; it preserves the last sample.
- More than seven seconds since the last valid ENV sets `stale=true`.
- Serial disconnect sets `connected=false`; the age calculation continues.
- A reconnect does not convert old data into fresh data.
- Gateway restart loses history and latest sample.
- Device reset loses date/time and requires synchronization again.

## Testing

Firmware host tests cover:

- protocol probe reset;
- legal/illegal seven-byte packets;
- ENV, ERR, ACK, and TIME message formatting;
- successful DHT sample vs failed sample reporting decisions.

Gateway tests use deterministic line fixtures without a physical serial port:

- every message parser;
- malformed/unknown lines;
- stale at 7 seconds;
- 180-sample cap;
- ERR preserving valid sample;
- disconnect/reconnect state;
- sync state machine including 202, confirmation, rejection, and timeout.

HTTP integration tests cover `/`, `/api/state`, `/api/sync`, no-store headers,
and service behavior without serial.

Hardware acceptance follows T1-T10 plus the revised probe tests. Real hardware
results and simulator results are recorded separately. Phone hotspot testing
requires a real phone or is marked not tested.

## Out of Scope

- RTC, automatic date carry, or retained clock after reset.
- Wi-Fi on the STM32.
- A framed, checksummed, or acknowledged reliability protocol for telemetry.
- Persistent gateway history.
- Cloud access or authentication.
- Random/synthetic replacement for real acceptance data.
