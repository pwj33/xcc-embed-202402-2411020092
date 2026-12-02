# UART DHT11 Web Gateway Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Extend the validated STM32 clock/DHT11 firmware with line telemetry and build a Python HTTP gateway with a responsive real-data phone page, bounded cache, stale/error states, and device-confirmed time synchronization.

**Architecture:** The STM32 keeps all local peripherals and emits ENV/ERR/ACK/TIME lines from its main loop. A threaded Python gateway solely owns COM6, parses lines into a locked state store, sends seven `0xFF` boundary probes plus the existing seven-byte clock packet, serves JSON and the page on port 8765, and marks synchronization successful only after a device TIME line.

**Tech Stack:** STM32F407ZET6, STM32 HAL, Keil MDK, ARM Compiler 6, C99, MinGW GCC host tests, Python 3.12, pyserial, standard-library `unittest` and `ThreadingHTTPServer`, vanilla HTML/CSS/JavaScript/Canvas.

**Spec:** `docs/superpowers/specs/2026-12-01-uart-dht-web-gateway-design.md`

## Global Constraints

- Preserve `D:\stm32Project\UartDhtLab_Submission`; all changes occur in `D:\stm32Project\UartDhtWebLab`.
- Keep HSE 8 MHz, SYSCLK 168 MHz, TIM6 prescaler 8399/period 9999, and TIM7 prescaler 83/period 999.
- Keep USART1 PA9/PA10 at 115200, 8N1, no hardware flow control.
- Keep PC13 DHT11, FSMC LCD and seven-segment display, and PE0/PE1/PE2 adjustments.
- Telemetry lines are CRLF terminated ASCII.
- ENV format is `ENV,<seq>,<humidity_tenths>,<temperature_tenths>,<device_clock>`.
- ERR format is `ERR,<seq>,<code>,<device_clock>`.
- ACK/TIME formats are `ACK,PROBE`, `ACK,TIME`, `TIME,OK,<datetime>`, and `TIME,ERR,INVALID`.
- Seven `0xFF` bytes reset the firmware packet boundary; then seven real bytes carry year offset, month, day, weekday, hour, minute, second.
- HTTP 202 means queued only; only `TIME,OK` means synchronized.
- The HTTP service binds `0.0.0.0:8765`.
- The simulator binds `127.0.0.1:8766` and is visibly marked as simulated.
- Port 9000 is documented ESP direct-Wi-Fi reference behavior and is not opened in this USB route.
- Gateway history is capped at 180 valid samples and is not persisted.
- More than seven seconds without a valid ENV means stale.
- ERR and disconnect preserve the last value but never display it as currently normal.
- No RTC, auto date carry, cloud, authentication, or random hardware substitute is added.

---

### Task 1: Firmware Protocol and Telemetry Formatting

**Files:**
- Modify: `Core/Inc/app_protocol.h`
- Modify: `Core/Src/app_protocol.c`
- Create: `Core/Inc/app_telemetry.h`
- Create: `Core/Src/app_telemetry.c`
- Create: `tests/host/test_protocol_reset.c`
- Create: `tests/host/test_telemetry_format.c`
- Modify: `tests/host/run_tests.ps1`

**Interfaces:**
- Consumes: existing `AppProtocol`, `AppDateTime`, and DHT raw bytes.
- Produces: `AppProtocol_ResetPacket(AppProtocol *)`, `AppTelemetry_FormatEnv(...)`, `AppTelemetry_FormatErr(...)`, `AppTelemetry_FormatTimeOk(...)`, and `AppTelemetry_FormatTimeErr(...)`.

- [x] **Step 1: Write failing probe-reset tests**

```c
#include <assert.h>
#include <stdint.h>
#include "app_protocol.h"

int main(void)
{
  AppProtocol parser;
  AppDateTime value;
  const uint8_t good[7] = {26, 11, 28, 6, 9, 41, 33};

  AppProtocol_Init(&parser);
  assert(AppProtocol_Consume(&parser, 0x55U, &value) == APP_PROTOCOL_PENDING);
  AppProtocol_ResetPacket(&parser);
  assert(parser.packet_pos == 0U);
  for (uint8_t i = 0U; i < 7U; ++i) {
    AppProtocolResult result = AppProtocol_Consume(&parser, good[i], &value);
    assert(result == (i == 6U ? APP_PROTOCOL_ACCEPTED : APP_PROTOCOL_PENDING));
  }
  assert(value.year == 2026U && value.second == 33U);
  return 0;
}
```

- [x] **Step 2: Verify RED**

Run:

```powershell
gcc -std=c99 -Wall -Wextra -Werror -ICore/Inc tests/host/test_protocol_reset.c Core/Src/app_protocol.c -o tests/host/bin/test_protocol_reset.exe
```

Expected: compile error because `AppProtocol_ResetPacket` is not declared.

- [x] **Step 3: Write failing telemetry-format tests**

```c
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "app_telemetry.h"

int main(void)
{
  char line[96];
  const AppDateTime clock = {2026U, 11U, 28U, 6U, 13U, 2U, 22U};
  const uint8_t raw[5] = {63U, 0U, 20U, 8U, 91U};

  assert(AppTelemetry_FormatEnv(42U, raw, &clock, line, sizeof(line)) > 0U);
  assert(strcmp(line, "ENV,42,630,208,2026-11-28 Saturday 13:02:22\r\n") == 0);
  assert(AppTelemetry_FormatErr(43U, 3U, &clock, line, sizeof(line)) > 0U);
  assert(strcmp(line, "ERR,43,3,2026-11-28 Saturday 13:02:22\r\n") == 0);
  assert(AppTelemetry_FormatTimeOk(&clock, line, sizeof(line)) > 0U);
  assert(strcmp(line, "TIME,OK,2026-11-28 Saturday 13:02:22\r\n") == 0);
  assert(AppTelemetry_FormatTimeErr(line, sizeof(line)) > 0U);
  assert(strcmp(line, "TIME,ERR,INVALID\r\n") == 0);
  puts("telemetry format tests passed");
  return 0;
}
```

- [x] **Step 4: Verify RED**

Run:

```powershell
gcc -std=c99 -Wall -Wextra -Werror -ICore/Inc tests/host/test_telemetry_format.c Core/Src/app_telemetry.c -o tests/host/bin/test_telemetry_format.exe
```

Expected: compile error because the telemetry header and implementation do not exist.

- [x] **Step 5: Implement reset and formatting**

`AppProtocol_ResetPacket` only clears packet bytes and `packet_pos`; it must not
clear accepted/rejected statistics. Telemetry formatting uses a bounded
writer, the seven weekday names, humidity `raw[0] * 10 + raw[1]`, and signed
temperature `raw[2] * 10 + (raw[3] & 0x7F)`.

Formatters return the number of characters written, excluding NUL, or 0 when
the buffer is too small.

- [x] **Step 6: Verify GREEN and commit**

Add both tests to `tests/host/run_tests.ps1`, run the full host suite, and
commit:

```powershell
git add Core/Inc/app_protocol.h Core/Src/app_protocol.c Core/Inc/app_telemetry.h Core/Src/app_telemetry.c tests/host
git commit -m "feat: add text telemetry and packet probe reset"
```

### Task 2: Gateway Parser State and Cache

**Files:**
- Create: `gateway/__init__.py`
- Create: `gateway/protocol.py`
- Create: `gateway/sync.py`
- Create: `gateway/state.py`
- Create: `tests/gateway/test_protocol.py`
- Create: `tests/gateway/test_state.py`

**Interfaces:**
- Consumes: CRLF text lines and injected `datetime` values.
- Produces: `parse_line(str)`, `SyncManager`, and `TelemetryStore`.

- [x] **Step 1: Write failing parser tests**

```python
import unittest
from gateway.protocol import parse_line


class ProtocolTests(unittest.TestCase):
    def test_env_line(self):
        message = parse_line("ENV,42,630,208,2026-11-28 13:02:22")
        self.assertEqual(message.kind, "ENV")
        self.assertEqual(message.sequence, 42)
        self.assertEqual(message.humidity, 63.0)
        self.assertEqual(message.temperature, 20.8)
        self.assertEqual(message.device_clock, "2026-11-28 13:02:22")

    def test_err_ack_and_time_lines(self):
        error = parse_line("ERR,43,3,2026-11-28 13:02:24")
        self.assertEqual((error.kind, error.sequence, error.code), ("ERR", 43, 3))
        self.assertEqual(parse_line("ACK,PROBE").kind, "ACK_PROBE")
        self.assertEqual(parse_line("ACK,TIME").kind, "ACK_TIME")
        self.assertEqual(
            parse_line("TIME,OK,2026-11-28 Saturday 13:03:00").ok, True
        )
        self.assertEqual(parse_line("TIME,ERR,INVALID").ok, False)

    def test_unknown_and_malformed_lines_are_ignored(self):
        self.assertIsNone(parse_line("hello"))
        self.assertIsNone(parse_line("ENV,1,2"))
        self.assertIsNone(parse_line("TIME,MAYBE,xx"))
```

- [x] **Step 2: Write failing store tests**

```python
import unittest
from datetime import datetime, timedelta
from gateway.state import TelemetryStore


class StoreTests(unittest.TestCase):
    def setUp(self):
        self.store = TelemetryStore()
        self.t0 = datetime(2026, 11, 28, 13, 2, 22)
        self.store.accept_line(
            "ENV,1,630,208,2026-11-28 13:02:22", received_at=self.t0
        )

    def test_error_preserves_value(self):
        self.store.accept_line(
            "ERR,2,3,2026-11-28 13:02:24",
            received_at=self.t0 + timedelta(seconds=2),
        )
        state = self.store.snapshot(now=self.t0 + timedelta(seconds=2))
        self.assertEqual(state["sample"]["humidity"], 63.0)
        self.assertEqual(state["sensor"]["status"], "error")
        self.assertFalse(state["quality"]["stale"])

    def test_stale_after_seven_seconds(self):
        state = self.store.snapshot(now=self.t0 + timedelta(seconds=7.01))
        self.assertTrue(state["quality"]["stale"])

    def test_history_is_capped_at_180(self):
        for seq in range(2, 183):
            self.store.accept_line(
                f"ENV,{seq},630,208,2026-11-28 13:02:22",
                received_at=self.t0 + timedelta(seconds=seq),
            )
        state = self.store.snapshot(now=self.t0 + timedelta(seconds=182))
        self.assertEqual(len(state["history"]), 180)
        self.assertEqual(state["history"][-1]["seq"], 182)

    def test_disconnect_does_not_make_data_fresh(self):
        self.store.set_connected(False, self.t0 + timedelta(seconds=8))
        state = self.store.snapshot(now=self.t0 + timedelta(seconds=8))
        self.assertFalse(state["serial"]["connected"])
        self.assertTrue(state["quality"]["stale"])
```

- [x] **Step 3: Verify RED**

```powershell
py -3.12 -m unittest discover -s tests/gateway -p "test_*.py" -v
```

Expected: import failure because `gateway.protocol` and `gateway.state` do not exist.

- [x] **Step 4: Implement parser and state**

Create immutable parsed message dataclasses. Strictly validate field counts and
integer conversion. Unknown or malformed lines return `None`.

`TelemetryStore` is protected by `threading.RLock`. It stores only valid ENV in
history and latest sample, ERR metadata separately, a 180-element deque, and
serial state. `snapshot()` returns JSON-safe dictionaries and uses the injected
`now` to calculate age to tenths of a second.

- [x] **Step 5: Implement and test sync state machine**

`SyncManager.request(now)` returns a monotonically increasing request ID and
enters `queued`. `mark_sent` enters `awaiting_ack`, `mark_ack` enters
`pending`, and TIME enters `confirmed` or `rejected`. Expiration after three
seconds enters `timeout`. Add tests for those five transitions to
`tests/gateway/test_state.py`.

- [x] **Step 6: Verify GREEN and commit**

```powershell
py -3.12 -m unittest discover -s tests/gateway -p "test_*.py" -v
git add gateway tests/gateway
git commit -m "feat: parse telemetry and maintain bounded gateway cache"
```

### Task 3: Serial Worker and Reconnection

**Files:**
- Create: `gateway/serial_worker.py`
- Create: `tests/gateway/test_serial_worker.py`

**Interfaces:**
- Consumes: `TelemetryStore`, `SyncManager`, `serial.Serial`, port name, and a sync request queue.
- Produces: `SerialWorker.start()`, `SerialWorker.stop()`, `SerialWorker.request_sync(now)`, and injected serial factory support.

- [x] **Step 1: Write failing request-packet tests**

```python
import unittest
from datetime import datetime
from gateway.serial_worker import make_time_packet, make_probe_packet


class PacketTests(unittest.TestCase):
    def test_probe_is_seven_ff(self):
        self.assertEqual(make_probe_packet(), b"\xFF" * 7)

    def test_time_packet(self):
        packet = make_time_packet(datetime(2026, 11, 28, 9, 41, 33))
        self.assertEqual(packet, bytes((26, 11, 28, 6, 9, 41, 33)))
```

- [x] **Step 2: Verify RED**

```powershell
py -3.12 -m unittest tests.gateway.test_serial_worker -v
```

Expected: module import failure.

- [x] **Step 3: Implement serial thread**

Use `pyserial.readline()` with a short timeout. On each line:

1. Parse it.
2. Pass ENV/ERR to `TelemetryStore.accept_line`.
3. Pass ACK/TIME to `SyncManager`.
4. Update the store's last receive time.

On a synchronization queue item, write probe plus packet, call
`SyncManager.mark_sent`, and flush. Serial errors set
`store.set_connected(False)`, close the handle, and retry the same port after
two seconds. `stop()` sets an event and joins the thread.

- [x] **Step 4: Add deterministic worker tests**

Create a fake serial object with a scripted list of `readline()` results and a
write recorder. Verify:

- one ENV reaches the store;
- one ERR preserves the sample;
- a queued sync writes exactly probe plus packet;
- `TIME,OK` confirms;
- a raised `SerialException` sets disconnected;
- reconnect retries the same configured port.

- [x] **Step 5: Verify GREEN and commit**

```powershell
py -3.12 -m unittest tests.gateway.test_serial_worker -v
git add gateway/serial_worker.py tests/gateway/test_serial_worker.py
git commit -m "feat: stream serial telemetry and reconnect gateway"
```

### Task 4: HTTP Server and API

**Files:**
- Create: `gateway/http_server.py`
- Create: `gateway/app.py`
- Create: `tests/gateway/test_http.py`

**Interfaces:**
- Consumes: `TelemetryStore`, `SyncManager`, `SerialWorker`, and `gateway/static`.
- Produces: `make_server(host, port, store, sync, request_sync)`, `/`, `/api/state`, and `/api/sync`.

- [x] **Step 1: Write failing HTTP integration tests**

```python
import json
import threading
import unittest
from urllib.request import Request, urlopen
from gateway.http_server import make_server
from gateway.state import TelemetryStore
from gateway.sync import SyncManager


class HttpTests(unittest.TestCase):
    def setUp(self):
        self.store = TelemetryStore()
        self.sync = SyncManager()
        self.server = make_server(
            "127.0.0.1", 0, self.store, self.sync, lambda: "req-1"
        )
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
        self.base = f"http://127.0.0.1:{self.server.server_port}"

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join(timeout=2)

    def test_state_and_no_store(self):
        with urlopen(self.base + "/api/state") as response:
            self.assertEqual(response.status, 200)
            self.assertEqual(response.headers["Cache-Control"], "no-store")
            self.assertEqual(json.loads(response.read())["quality"]["threshold_seconds"], 7)

    def test_sync_returns_202_not_success(self):
        request = Request(self.base + "/api/sync", data=b"", method="POST")
        with urlopen(request) as response:
            body = json.loads(response.read())
            self.assertEqual(response.status, 202)
            self.assertEqual(body["request_id"], "req-1")
            self.assertNotEqual(body["state"], "confirmed")

    def test_index_is_served(self):
        with urlopen(self.base + "/") as response:
            html = response.read().decode("utf-8")
            self.assertIn("ENV / STATION", html)
```

- [x] **Step 2: Verify RED**

```powershell
py -3.12 -m unittest tests.gateway.test_http -v
```

Expected: import failure because the HTTP module does not exist.

- [x] **Step 3: Implement server**

Bind via `ThreadingHTTPServer`. Serve static files only from the packaged
`gateway/static` directory. Add `Cache-Control: no-store` to API responses.
Return JSON with UTF-8 and explicit status.

`POST /api/sync` returns 503 when serial is disconnected, otherwise the
callback's request ID and HTTP 202. The callback enqueues work; it must not
wait for TIME.

- [x] **Step 4: Implement CLI**

`gateway/app.py` supports:

```text
--port COM6
--http-port 8765
--bind 0.0.0.0
--simulate
```

Normal mode starts the serial worker and HTTP server. `--simulate` binds port
8766 by default, generates deterministic non-hardware samples, and adds a
visible simulation flag to state.

- [x] **Step 5: Verify GREEN and commit**

```powershell
py -3.12 -m unittest discover -s tests/gateway -p "test_*.py" -v
git add gateway tests/gateway
git commit -m "feat: serve telemetry and synchronization over HTTP"
```

### Task 5: Reference-Style Responsive Page

**Files:**
- Create: `gateway/static/index.html`
- Create: `gateway/static/style.css`
- Create: `gateway/static/app.js`
- Modify: `tests/gateway/test_http.py`

**Interfaces:**
- Consumes: `/api/state` and `POST /api/sync`.
- Produces: one-second polling UI with real/simulated, connected, stale, error, and sync states.

- [x] **Step 1: Implement semantic page structure**

Include:

```html
<header>ENV / STATION <span>STM32 · DHT11</span></header>
<main>
  <section class="hero">
    <p>LOCAL ENVIRONMENT TELEMETRY</p>
    <h1>感知此刻的环境</h1>
    <p>温度与湿度，来自开发板的实时测量。</p>
    <p id="connection"><i></i><span>正在连接</span></p>
  </section>
  <section class="measurements">...</section>
  <section class="trend">...</section>
  <section class="metadata">...</section>
  <button id="sync">使用上位机时间校准开发板</button>
</main>
```

Include a `SIMULATION` banner hidden unless `state.simulation` is true.

- [x] **Step 2: Implement style from reference**

Use navy backgrounds, mint temperature, blue humidity, thin slate dividers,
wide letter spacing on labels, large numeric readings, a dark bordered
calibration button, and single-column mobile / wider desktop grids. Use no
remote fonts or assets.

- [x] **Step 3: Implement polling and charts**

`app.js` polls once per second:

```javascript
async function refresh() {
  const response = await fetch('/api/state', {cache: 'no-store'});
  const state = await response.json();
  render(state);
}
setInterval(() => refresh().catch(showServiceUnavailable), 1000);
```

Render text with `textContent`. Use Canvas with `devicePixelRatio` scaling.
Temperature and humidity use independent normalized scales for their
sparklines. The 180-sample trend chart draws both series, grid lines, and time
labels without a library.

- [x] **Step 4: Implement state semantics**

- Missing sample: display `--` and no fake chart point.
- Error: keep values, display `采集异常` and code.
- Stale: keep values, display `数据已过期`.
- Disconnect: keep last values but show `设备断开`.
- Service fetch failure: show `服务不可用`.
- Sync click: show `排队中`; 202 is not success; poll until confirmed/rejected/timeout.

- [x] **Step 5: Browser-verify**

Use `agent-browser` to run the simulator on 8766, inspect at 390x844 and a
desktop viewport, capture screenshots, exercise the sync button, and verify
that simulated state is visibly marked.

- [x] **Step 6: Commit**

```powershell
git add gateway/static tests/gateway/test_http.py
git commit -m "feat: add responsive dark telemetry dashboard"
```

### Task 6: Firmware Main-Loop Integration and Keil Build

**Files:**
- Modify: `Core/Src/main.c`
- Modify: `Core/Src/app_protocol.c`
- Modify: `Core/Inc/app_protocol.h`
- Modify: `MDK-ARM/Template.uvprojx`
- Modify: `Template.ioc`
- Modify: `pc_set_time.py`

**Interfaces:**
- Consumes: Task 1 formatters and existing queue/clock/DHT/display modules.
- Produces: real ENV/ERR/ACK/TIME lines and finalized AXF/HEX.

- [x] **Step 1: Wire real firmware messages**

Remove per-byte binary ACK transmission. Track a contiguous `0xFF` probe run
and emit one `ACK,PROBE`. On a complete time packet emit `ACK,TIME`, then
commit and emit TIME OK or reject and emit TIME ERR.

Track `dht11.successes + dht11.failures`; when it changes, emit exactly one
ENV or ERR. Send telemetry through a bounded main-loop helper around
`HAL_UART_Transmit`; do not transmit from interrupts.

- [x] **Step 2: Add telemetry source to Keil**

Add `app_telemetry.c` once, keep the existing include paths, and keep the
validated rearm retry logic.

- [x] **Step 3: Build**

```powershell
& 'D:\Keil_v5\UV4\UV4.exe' -r `
  'D:\stm32Project\UartDhtWebLab\MDK-ARM\Template.uvprojx' `
  -j0 -o 'D:\stm32Project\UartDhtWebLab\MDK-ARM\build_result.txt'
```

Expected: zero errors and generated AXF/HEX.

- [x] **Step 4: Add gateway-compatible manual sync script**

Update `pc_set_time.py` to send seven `0xFF` probes, send the seven-byte time
packet, then read text until TIME result. HTTP 202 behavior belongs only to the
web gateway; this CLI reports only device TIME.

- [x] **Step 5: Flash and verify local behavior**

Use Keil `-f`, confirm `Verify OK`, run without debugger, and verify LCD clock,
buttons, seven-segment display and real ENV lines remain operational.

- [x] **Step 6: Commit**

```powershell
git add Core MDK-ARM Template.ioc pc_set_time.py
git commit -m "feat: publish firmware telemetry and confirmed time results"
```

### Task 7: Layered Hardware and Network Acceptance

**Files:**
- Create: `tests/hardware/uart_messages.txt`
- Create: `tests/hardware/http_state.json`
- Create: `tests/hardware/acceptance.md`
- Create: `tests/hardware/screenshots/`

**Interfaces:**
- Consumes: final firmware, COM6, gateway, browser, and hotspot.
- Produces: T1-T10 evidence and probe-resync evidence.

- [x] **Step 1: Verify T1 and T2**

Reset without debugger. Confirm LCD local functions and CRLF ENV lines every
successful DHT sample. Record exact line examples and the development-board
software clock.

- [x] **Step 2: Verify HTTP cache behavior**

Start the real gateway on COM6 and port 8765. Access `/api/state` repeatedly
without writing serial commands. Verify values update only because a new ENV
arrived, not because HTTP opened the device.

- [x] **Step 3: Verify T3 and T5**

Open the page at `http://127.0.0.1:8765`. Verify one-second updates, sequence,
receive time, device clock, and min/max. Click sync; assert HTTP 202 appears as
queued, then success only after TIME OK.

- [x] **Step 4: Verify T6 and probe resynchronization**

Send legal, invalid month, invalid day, and weekday-zero packets through the
gateway. Prepend 1, 2, 3, 4, 5, and 6 controllable dummy bytes before the
`0xFF` probe and verify recovery each time. Record that arbitrary malformed
streams are not guaranteed.

- [x] **Step 5: Verify T7 and T8**

Use the teacher-approved failure-injection copy for real DHT error evidence if
available. Verify the page keeps the old reading and shows error. Stop valid
ENV for more than seven seconds and verify stale. Mark simulated error
separately if hardware injection is unavailable.

- [ ] **Step 6: Verify T9 and T10**

Unplug and reconnect USB on COM6. Record disconnected, reconnect, and new ENV.
Stop the HTTP service and verify the page shows service unavailable; restart
and verify recovery without fabricated success.

- [ ] **Step 7: Verify hotspot and phone**

Choose one actual hotspot method and record adapter, computer IP, port, and
phone URL. Verify desktop loopback and phone Wi-Fi pages show the same gateway
state. If no physical phone is available, record that item as not tested.

- [x] **Step 8: Capture browser evidence**

Use `agent-browser` at phone and desktop sizes, save PNGs under
`tests/hardware/screenshots`, and keep simulated screenshots clearly named.

- [ ] **Step 9: Commit evidence**

```powershell
git add tests/hardware
git commit -m "test: record UART web gateway acceptance evidence"
```

### Task 8: Report, Startup Instructions, and Final Verification

**Files:**
- Replace: `readme.md`
- Replace: `实验报告.md`
- Replace: `测试记录.md`
- Replace: `HEX_UPDATED.md`
- Create: `requirements.txt`
- Create: `start_gateway.ps1`
- Create: `start_simulator.ps1`

**Interfaces:**
- Consumes: final code, build, tests, network results, and screenshots.
- Produces: reproducible submission.

- [x] **Step 1: Add reproducible launch commands**

`requirements.txt` contains `pyserial==3.5`. Startup scripts use `py -3.12`,
resolve paths from `$PSScriptRoot`, and expose port/bind arguments.

- [x] **Step 2: Write report**

Explain the complete path, message semantics, old binary ACK incompatibility,
HTTP 202 vs TIME OK, 7-second stale rule, 180 samples, 0xFF rationale, port
9000/8765/8766 ownership, hotspot IP ownership, one real debugging case, AI
assistance, and all untested hardware items.

- [x] **Step 3: Final verification**

Run fresh:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\host\run_tests.ps1
py -3.12 -m unittest discover -s tests/gateway -p "test_*.py" -v
py -3.12 -m py_compile gateway\*.py pc_set_time.py
```

Rebuild Keil, confirm zero errors, verify AXF/HEX hashes, and confirm the final
flash log says Verified OK.

- [x] **Step 4: Commit final deliverables**

```powershell
git add -A
git commit -m "docs: finalize UART DHT web gateway submission"
```
