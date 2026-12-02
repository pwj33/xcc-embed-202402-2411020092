# UART Clock and DHT11 Monitor Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build and verify the complete route B STM32F407 UART clock and DHT11 monitor in the preserved submission project.

**Architecture:** Keep the CubeMX-generated peripheral setup and Keil startup flow, add focused application modules for parser, clock, UART queue, buttons, DHT11, and LCD. USART and sensor interrupts collect bounded data; the main loop advances application state and redraws changed display fields. Protocol and clock logic are pure C and tested with MinGW before hardware integration.

**Tech Stack:** STM32F407ZET6, STM32 HAL, STM32CubeMX `.ioc`, Keil MDK 5, ARM Compiler 6, C99/C11, MinGW GCC host tests, Python 3 plus pyserial.

**Spec:** `docs/superpowers/specs/2026-11-28-uart-dht-clock-design.md`

## Global Constraints

- Use route B only: STM32CubeMX plus Keil MDK and ARM Compiler 6.
- Preserve the original `D:\stm32Project\UartDhtLab` directory unchanged.
- USART1 uses PA9/PA10, 115200 baud, 8 data bits, one stop bit, no parity, no flow control.
- TIM6 uses prescaler 8399 and period 9999; TIM7 uses prescaler 83 and period 999.
- The target has 512 KiB Flash at `0x08000000` and 128 KiB SRAM at `0x20000000`.
- Protocol order is year offset, month, day, weekday, hour, minute, second.
- Valid year is 2000-2099; weekdays are 1-7 and are not recomputed from the date.
- Every received byte produces one cumulative `uint8_t` ACK; ACK wraps from 255 to 0.
- A packet is committed only after all seven fields pass validation.
- DHT11 is on PC13, first attempt occurs after at least 2 seconds, and exchanges are separated by at least 2 seconds.
- DHT failure retains the last valid reading and never pauses the clock, UART, or seven-segment scan.
- LCD is 320 by 240; the upper panel is white and the lower panel begins at y=120 and is blue.
- No RTC, automatic date advance, or protocol additions are in scope.

---

### Task 1: Protocol Parser

**Files:**
- Create: `tests/host/test_protocol.c`
- Create: `Core/Inc/app_types.h`
- Create: `Core/Inc/app_protocol.h`
- Create: `Core/Src/app_protocol.c`

**Interfaces:**
- Consumes: raw bytes in wire order and an `AppDateTime` destination.
- Produces: `AppProtocol_Init`, `AppProtocol_Consume`, `AppProtocol_DaysInMonth`, and `AppProtocolResult`.

- [x] **Step 1: Write the failing parser tests**

```c
#include <assert.h>
#include <stdio.h>
#include "app_protocol.h"

static void feed(AppProtocol *p, const uint8_t *bytes, size_t n,
                 AppProtocolResult *last, AppDateTime *accepted)
{
  size_t i;
  for (i = 0; i < n; i++)
    *last = AppProtocol_Consume(p, bytes[i], accepted);
}

int main(void)
{
  const uint8_t good[7] = {0x1A, 0x0B, 0x1C, 0x06, 0x09, 0x29, 0x21};
  const uint8_t bad_month[7] = {0x1A, 0x0D, 0x1C, 0x06, 0x09, 0x29, 0x21};
  const uint8_t bad_day[7] = {0x1A, 0x02, 0x1E, 0x01, 0x09, 0x29, 0x21};
  const uint8_t bad_weekday[7] = {0x1A, 0x0B, 0x1C, 0x00, 0x09, 0x29, 0x21};
  AppProtocol p;
  AppDateTime value = {0};
  AppProtocolResult result = APP_PROTOCOL_PENDING;

  AppProtocol_Init(&p);
  feed(&p, good, 7, &result, &value);
  assert(result == APP_PROTOCOL_ACCEPTED);
  assert(value.year == 2026 && value.month == 11 && value.day == 28);
  assert(value.weekday == 6 && value.hour == 9);
  assert(value.minute == 41 && value.second == 33);
  assert(p.frames_accepted == 1);

  AppProtocol_Init(&p);
  feed(&p, bad_month, 7, &result, &value);
  assert(result == APP_PROTOCOL_REJECTED);
  assert(p.frames_rejected == 1);

  AppProtocol_Init(&p);
  feed(&p, bad_day, 7, &result, &value);
  assert(result == APP_PROTOCOL_REJECTED);

  AppProtocol_Init(&p);
  feed(&p, bad_weekday, 7, &result, &value);
  assert(result == APP_PROTOCOL_REJECTED);
  assert(AppProtocol_DaysInMonth(2000, 2) == 29);
  assert(AppProtocol_DaysInMonth(1900, 2) == 28);
  assert(AppProtocol_DaysInMonth(2024, 2) == 29);
  assert(AppProtocol_DaysInMonth(2026, 2) == 28);

  AppProtocol_Init(&p);
  assert(AppProtocol_Consume(&p, 0x1A, &value) == APP_PROTOCOL_PENDING);
  assert(p.packet_pos == 1);
  puts("protocol tests passed");
  return 0;
}
```

- [x] **Step 2: Run the test and verify RED**

Run:

```powershell
gcc -std=c99 -Wall -Wextra -Werror -ICore/Inc tests/host/test_protocol.c Core/Src/app_protocol.c -o tests/host/test_protocol.exe
```

Expected: compilation fails because `app_protocol.h` and `app_protocol.c` do not exist.

- [x] **Step 3: Implement the minimal parser and types**

Create `app_types.h` with the seven-field `AppDateTime` structure. Create
`app_protocol.h` with the result enum and parser state. Create
`app_protocol.c` so `AppProtocol_Consume` appends to `packet_pos`, resets at
seven bytes, validates a temporary `AppDateTime`, updates byte/frame counters,
and returns accepted only for a fully legal packet. Month length is selected
only after validating month 1-12.

- [x] **Step 4: Run the test and verify GREEN**

Run the command from Step 2, then:

```powershell
.\tests\host\test_protocol.exe
```

Expected: exit code 0 and output `protocol tests passed`.

- [x] **Step 5: Commit Task 1**

```powershell
git add Core/Inc/app_types.h Core/Inc/app_protocol.h Core/Src/app_protocol.c tests/host/test_protocol.c
git commit -m "feat: add validated seven-byte clock protocol"
```

### Task 2: Software Clock

**Files:**
- Create: `tests/host/test_clock.c`
- Create: `Core/Inc/app_clock.h`
- Create: `Core/Src/app_clock.c`

**Interfaces:**
- Consumes: `AppDateTime`.
- Produces: `AppClock_Reset`, `AppClock_Get`, `AppClock_Set`, `AppClock_TickOneSecond`, and `AppClock_Adjust`.

- [x] **Step 1: Write the failing clock tests**

```c
#include <assert.h>
#include <stdio.h>
#include "app_clock.h"

int main(void)
{
  AppClock clock;
  AppDateTime now;
  const AppDateTime set_value = {2026, 11, 28, 6, 23, 59, 59};

  AppClock_Reset(&clock);
  AppClock_Get(&clock, &now);
  assert(now.year == 2026 && now.month == 11 && now.day == 28);
  assert(now.weekday == 6 && now.hour == 9);
  assert(now.minute == 41 && now.second == 33);

  AppClock_Set(&clock, &set_value);
  AppClock_TickOneSecond(&clock);
  AppClock_Get(&clock, &now);
  assert(now.day == 28 && now.hour == 0);
  assert(now.minute == 0 && now.second == 0);

  AppClock_Adjust(&clock, APP_CLOCK_HOUR);
  AppClock_Adjust(&clock, APP_CLOCK_MINUTE);
  AppClock_Adjust(&clock, APP_CLOCK_SECOND);
  AppClock_Get(&clock, &now);
  assert(now.hour == 1 && now.minute == 1 && now.second == 1);
  puts("clock tests passed");
  return 0;
}
```

- [x] **Step 2: Run the test and verify RED**

```powershell
gcc -std=c99 -Wall -Wextra -Werror -ICore/Inc tests/host/test_clock.c Core/Src/app_clock.c -o tests/host/test_clock.exe
```

Expected: compilation fails because `app_clock.h` and `app_clock.c` do not exist.

- [x] **Step 3: Implement the clock**

Reset to 2026-11-28 Saturday 09:41:33. Tick seconds with minute and hour
carry only; preserve the date at midnight. Field adjustment wraps each field
at 60 or 24 and ignores unknown fields.

- [x] **Step 4: Run the test and verify GREEN**

```powershell
gcc -std=c99 -Wall -Wextra -Werror -ICore/Inc tests/host/test_clock.c Core/Src/app_clock.c -o tests/host/test_clock.exe
.\tests\host\test_clock.exe
```

Expected: exit code 0 and output `clock tests passed`.

- [x] **Step 5: Commit Task 2**

```powershell
git add Core/Inc/app_clock.h Core/Src/app_clock.c tests/host/test_clock.c
git commit -m "feat: add software clock and button adjustments"
```

### Task 3: UART Queue and Debounced Buttons

**Files:**
- Create: `Core/Inc/app_uart.h`
- Create: `Core/Src/app_uart.c`
- Create: `Core/Inc/app_buttons.h`
- Create: `Core/Src/app_buttons.c`

**Interfaces:**
- Consumes: HAL UART/GPIO handles and `AppClock`.
- Produces: `AppUart_Init`, `AppUart_RxIRQ`, `AppUart_ErrorIRQ`, `AppUart_Pop`, `AppButtons_EdgeIRQ`, and `AppButtons_Task`.

- [x] **Step 1: Add bounded UART queue implementation**

Use a 128-byte array with `volatile uint8_t head`, `tail`, and statistics.
Producer is USART1 interrupt; consumer is main. Reject and count a push when
the next head equals tail. `AppUart_Init` calls `HAL_UART_Receive_IT` once.
`AppUart_ErrorIRQ` increments errors and rearms reception.

- [x] **Step 2: Add main-loop button debounce**

`AppButtons_EdgeIRQ` records a pending bit and edge tick for PE0/PE1/PE2.
`AppButtons_Task` waits 20 ms, reads the active-low pin, and calls
`AppClock_Adjust` once when it is still low. No HAL delay or display work is
allowed in the EXTI callback.

- [x] **Step 3: Verify compilation through the integrated Keil build**

Run the Keil build after Task 6 has added these files to the project. Expected:
zero errors and no implicit declaration warnings in the application files.

- [x] **Step 4: Commit Task 3**

```powershell
git add Core/Inc/app_uart.h Core/Src/app_uart.c Core/Inc/app_buttons.h Core/Src/app_buttons.c
git commit -m "feat: queue UART bytes and debounce clock buttons"
```

### Task 4: DHT11 Integration

**Files:**
- Create: `Core/Inc/dht11.h`
- Create: `Core/Src/dht11.c`

**Interfaces:**
- Consumes: PC13 GPIO, EXTI15_10, DWT, and `HAL_GetTick`.
- Produces: `DHT11_Init`, `DHT11_Task`, `DHT11_EdgeIRQ`, and `DHT11_State`.

- [x] **Step 1: Add the provided asynchronous driver**

Copy the supplied driver into `Core/Inc` and `Core/Src`. Keep open-drain PC13
operation, DWT timestamps, 2100 ms intervals, 20 ms start pulse, 10 ms capture
window, 41-pulse counting, pulse-width qualification, and five-byte checksum.
Successful data replaces `raw`; failures update status/statistics only.

- [x] **Step 2: Add the unique EXTI15_10 handler**

In `Core/Src/stm32f4xx_it.c`, the handler checks and clears GPIO_PIN_13 and
calls `DHT11_EdgeIRQ`. Do not route PC13 through the blocking GPIO callback.

- [x] **Step 3: Verify by Keil compilation**

Expected: `DHT11_State`, `DHT11_EdgeIRQ`, and EXTI symbols each appear once,
with no duplicate interrupt handler.

- [x] **Step 4: Commit Task 4**

```powershell
git add Core/Inc/dht11.h Core/Src/dht11.c Core/Src/stm32f4xx_it.c
git commit -m "feat: integrate asynchronous DHT11 acquisition"
```

### Task 5: LCD Presentation

**Files:**
- Create: `Core/Inc/app_display.h`
- Create: `Core/Src/app_display.c`

**Interfaces:**
- Consumes: `AppDateTime`, DHT statistics, DHT raw data, and LCD driver.
- Produces: `AppDisplay_Init` and `AppDisplay_Update`.

- [x] **Step 1: Implement static layout**

Clear white, fill blue from x=0,y=120 through x=319,y=239, center the title,
and draw fixed labels for temperature, humidity, and DHT status.

- [x] **Step 2: Implement changed-field redraw**

Redraw time only when six digits change. On date changes, fill y=100 through
y=115 white, then center the new date and weekday. Redraw lower values only
when DHT raw data or status changes. Show `--` before the first valid sample
and retain the last valid value after failure.

- [ ] **Step 3: Verify through Keil build and board display**

Expected after reset: white upper panel, blue lower panel, centered title and
date, visible running clock, and either valid DHT readings or an explicit
wait/error state.

- [x] **Step 4: Commit Task 5**

```powershell
git add Core/Inc/app_display.h Core/Src/app_display.c
git commit -m "feat: add responsive LCD clock and sensor layout"
```

### Task 6: Main Loop and Interrupt Wiring

**Files:**
- Modify: `Core/Src/main.c`
- Modify: `Core/Src/stm32f4xx_it.c`
- Modify: `Core/Src/usart.c`
- Modify: `Core/Src/gpio.c`
- Modify: `Template.ioc`
- Modify: `MDK-ARM/Template.uvprojx`

**Interfaces:**
- Consumes: all application modules and CubeMX peripheral handles.
- Produces: the complete firmware entry flow and interrupt callbacks.

- [x] **Step 1: Replace the application portion of main**

Initialize LCD, parser, clock, UART queue, buttons, and DHT11. Start TIM6 and
TIM7 interrupts. In each loop, pop at most one UART byte, increment the ACK,
send it, parse it, commit accepted values while masking only clock updates,
advance DHT11 and button tasks, and update changed LCD fields.

- [x] **Step 2: Replace unsafe callbacks**

USART callback only calls `AppUart_RxIRQ` and rearms. Add UART error callback.
EXTI callback only records button edges. TIM6 callback calls
`AppClock_TickOneSecond`. TIM7 callback retains one-digit scanning. Add
EXTI0 and EXTI15_10 handlers.

- [x] **Step 3: Add PC13 and PC13 EXTI configuration to the `.ioc`**

Configure PC13 as a GPIO EXTI signal managed by DHT11, enable EXTI15_10 NVIC,
and preserve all existing USART, FSMC, TIM6, TIM7, and pin settings.

- [x] **Step 4: Add new application C files to the Keil project**

Add `app_protocol.c`, `app_clock.c`, `app_uart.c`, `app_buttons.c`, `dht11.c`,
and `app_display.c` once each. Keep `Core/Inc` in include paths, MicroLIB
enabled, ARM Compiler 6 selected, and HEX creation enabled.

- [x] **Step 5: Build with Keil and inspect diagnostics**

```powershell
& 'D:\Keil_v5\UV4\UV4.exe' -r 'D:\stm32Project\UartDhtLab_Submission\MDK-ARM\Template.uvprojx' -j0 -o 'D:\stm32Project\UartDhtLab_Submission\MDK-ARM\build_result.txt'
Get-Content -Raw 'D:\stm32Project\UartDhtLab_Submission\MDK-ARM\build_result.txt'
```

Expected: `0 Error(s)`, output AXF and HEX present, and enough Flash/RAM
margin for the 512 KiB/128 KiB target.

- [x] **Step 6: Commit Task 6**

```powershell
git add Core/Src/main.c Core/Src/stm32f4xx_it.c Core/Src/usart.c Core/Src/gpio.c Template.ioc MDK-ARM/Template.uvprojx MDK-ARM/build_result.txt
git commit -m "feat: integrate UART clock and DHT11 application"
```

### Task 7: Hardware Acceptance and Deliverables

**Files:**
- Create: `pc_set_time.py` or copy corrected version from support code
- Create: `实验报告.md`
- Create: `测试记录.md`
- Create: `HEX_UPDATED.md`
- Modify: generated outputs under `MDK-ARM/Template/`

**Interfaces:**
- Consumes: built firmware and COM6 board connection.
- Produces: reproducible acceptance evidence and student report.

- [x] **Step 1: Flash the board using Keil/CMSIS-DAP**

Use the existing downloaded/debug session or `UV4` download path. Confirm the
new AXF timestamp and hex size. Do not certify board behavior if the probe is
not available.

- [x] **Step 2: Run automated serial checks**

Use `pc_set_time.py --port COM6` for valid calendar data and
`--repeat 40 --interval 0.2` for 280 accepted ACK bytes. Record every TX and
ACK line. Use a separate script or serial write for invalid packets and verify
all seven ACKs appear while the clock remains valid.

- [ ] **Step 3: Run manual acceptance T1-T10**

Record input, expected, observed, pass/fail, evidence, and limitations. Use
the LCD screenshots or photos for layout, weekday clearing, valid data, and
invalid rejection. Record at least one deliberate DHT error if safe to inject.

- [x] **Step 4: Verify documentation and source inventory**

Confirm the report explains byte order, ACK versus echo, atomic update,
checksum, interrupt responsibilities, T1-T10, one troubleshooting case, and
the no-RTC boundary. Confirm Core, Drivers, Keil project/startup, `.ioc`, AXF,
HEX, and test scripts are present.

- [ ] **Step 5: Commit deliverables**

```powershell
git add pc_set_time.py 实验报告.md 测试记录.md HEX_UPDATED.md MDK-ARM/Template/Template.axf MDK-ARM/Template/Template.hex
git commit -m "docs: add experiment report and acceptance evidence"
```
