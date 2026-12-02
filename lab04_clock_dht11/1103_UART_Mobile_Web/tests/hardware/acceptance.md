# Hardware and Network Acceptance

## Environment

- Date: 2026-12-01
- MCU: STM32F407ZET6 course board
- Serial: COM6, 115200, 8N1, no flow control
- CMSIS-DAP: `jixin.pro CMSIS-DAP_XH`, UID `0001A0000000`
- Keil: µVision 5.43.1, ARM Compiler 6.24
- Computer WLAN: Intel Wi-Fi 6E AX211, `10.143.49.213/24`
- Actual gateway: `http://127.0.0.1:8765`
- Simulator: `http://127.0.0.1:8766`
- Firmware download: `Programming Done`, `Verify OK`, `Application running`

## T1: Build, Download, Independent Run

The final firmware was built with zero errors, downloaded through CMSIS-DAP,
and run without a debugger. The gateway received real ENV samples and the
reported device clock continued to advance.

Evidence:

- `MDK-ARM/build_result.txt`
- `MDK-ARM/flash_result.txt`
- `tests/hardware/uart_messages.txt`

Result: PASS for firmware/gateway operation. The LCD itself was not photographed
in this run; software clock and DHT operation are evidenced by ENV.

## T2: Complete ENV Text Lines

Captured lines:

```text
ENV,16,390,240,2026-12-01 Tuesday 16:55:32
ENV,17,390,240,2026-12-01 Tuesday 16:55:35
ENV,18,390,240,2026-12-01 Tuesday 16:55:37
ENV,19,390,240,2026-12-01 Tuesday 16:55:39
```

Each successful DHT attempt produced one complete CRLF line.

Result: PASS.

## T3: Local HTTP Page

The real gateway was opened at `http://127.0.0.1:8765`. The browser showed
real 24.x °C and 38–39 %RH values, received time, device clock, sample sequence,
connection status, and history.

Evidence:

- `screenshots/desktop-real.png`
- `screenshots/mobile-real.png`
- `http_state_initial.json`

Result: PASS.

## T4: Telephone Access

The server is bound to `0.0.0.0:8765`, and the same API was reached locally
through the WLAN address `http://10.143.49.213:8765`.

No physical phone was available for an end-to-end telephone request. The
legacy WLAN driver reports hosted-network support unavailable. No hotspot or
phone result is claimed.

Result: NOT TESTED with a telephone. Wi-Fi-address binding is verified.

## T5: Time Synchronization

Browser button click produced HTTP 202, then the UI waited for device text:

```text
ACK,PROBE
ACK,TIME
TIME,OK,2026-12-01 Tuesday 16:57:29
```

The browser displayed `开发板已确认校时成功` only after TIME OK.

Evidence:

- `screenshots/mobile-real-sync-confirmed.png`
- `cli_time_ok.json`

Result: PASS.

## T6: Invalid Complete Date

Invalid packet:

```text
1A 0D 1C 06 09 29 21
```

Device response:

```text
ACK,PROBE
ACK,TIME
TIME,ERR,INVALID
```

The clock was not committed. The CLI exited nonzero.

Evidence: `invalid_time_rejection.txt`.

Result: PASS.

## T7: Real Controlled Sensor Failure

A separate project copy at `D:\stm32Project\UartDhtWebLab_FaultTest` alternated
successful DHT reads and checksum failures. It was used only for this test, then
the final firmware was downloaded again and verified.

The gateway captured:

```text
sample: 39.0 %RH, 24.1 °C
sensor.status: error
sensor.error_code: 3
quality.stale: false
```

The old valid sample remained visible, the error code was shown, and the
direction of the count continued.

Evidence:

- `fault_injection_state.json`
- `screenshots/mobile-real-fault.png`

Result: PASS with controlled real-hardware fault injection.

## T8: Seven-Second Stale

The CPU was halted while COM6 remained connected. After more than seven seconds
without ENV, `/api/state` returned:

```text
age_seconds: 10.41
stale: true
```

The browser displayed `数据已过期 · 超过 7 秒无有效样本` while retaining the last
readings.

Evidence:

- `stale_after_8s.json`
- `screenshots/mobile-real-stale.png`

Result: PASS.

## T9: USB Unplug and Replug

A physical USB unplug was not performed. Deterministic serial-worker tests
verify that a serial exception sets disconnected, keeps the same configured
port, retries after two seconds, and marks connection restored only after the
new serial handle is open. Gateway service stop/restart was tested separately.

Result: NOT TESTED for physical unplug. Reconnect logic covered by
`tests/gateway/test_serial_worker.py`.

## T10: HTTP Service Stop and Recovery

The real gateway process was stopped. The page polling observed HTTP failure and
displayed `HTTP 服务不可用 · 保留最后数据`. It did not display success or fresh
values. After restarting the gateway, the page returned to real-time data.

Evidence:

- `screenshots/mobile-service-unavailable.png`
- `reset_resynced_final_state.json`

Result: PASS.

## Revised Probe Recovery

The test script prepended 1 through 6 bytes of `0x55` before a seven-byte
`0xFF` probe and a legal real-time packet. Every case produced:

```text
ACK,PROBE
ACK,TIME
TIME,OK,<device time>
```

Evidence: `probe_resync.json`.

Result: PASS for 1–6 controlled byte offsets.

## Reset and Re-Synchronization

After a board reset, ENV reported the base clock:

```text
2026-11-28 Saturday 09:41:36
```

The web button then requested synchronization and received:

```text
2026-12-01 Tuesday 17:02:08
```

The next ENV reported the synchronized device clock.

Evidence:

- `reset_before_sync.json`
- `reset_after_sync.json`
- `reset_resynced_final_state.json`

Result: PASS.

## Port and Address Ownership

- 8765: actual computer gateway on this USB route.
- 8766: explicit local simulator; labels all data `SIMULATION`.
- 9000: no listener in this route. It refers to an ESP direct-Wi-Fi reference
  service; that IP would belong to the ESP, not the PC or STM32.
- `127.0.0.1`: computer-only loopback.
- `10.143.49.213`: current computer WLAN address, not an ESP or STM32 address.
