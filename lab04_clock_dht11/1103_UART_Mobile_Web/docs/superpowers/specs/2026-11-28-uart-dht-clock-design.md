# UART Clock and DHT11 Monitor Design

## Goal

Complete the course experiment on route B using STM32CubeMX configuration and
Keil MDK with ARM Compiler 6. The board receives a seven-byte clock packet on
USART1, validates and atomically applies it, keeps a software clock running,
reads the onboard DHT11 on PC13, and displays all state on the existing
ILI9341 LCD while preserving the seven-segment display and clock buttons.

## Existing Project

The untouched source is `D:\stm32Project\UartDhtLab`. The implementation copy
is `D:\stm32Project\UartDhtLab_Submission`. Chapter 11 supplies USART1, LCD,
FSMC, TIM6, TIM7, PE0/PE1/PE2 buttons, and the seven-segment display. The
provided asynchronous DHT11 support code supplies the PC13 edge-timestamp
state machine.

The existing USART callback writes date fields byte by byte. This is unsafe
for an invalid or misaligned packet. The existing button callback blocks in
an EXTI interrupt using `HAL_Delay`. Both behaviors will be removed.

## Architecture

`app_protocol` is a HAL-independent parser. It receives one byte at a time,
accumulates seven bytes, validates the complete candidate, and returns
accepted, rejected, or pending. It never updates the live clock directly.

`app_clock` owns calendar/time state and exposes reset, tick, adjust, set, and
snapshot operations. Main applies an accepted packet while TIM6 is masked for
only the duration of the copy. TIM6 calls the one-second tick.

`app_uart` contains a 128-byte single-producer/single-consumer ring. USART1
interrupt code only pushes the received byte and rearms reception. Main pops
one byte per loop, increments a `uint8_t` acknowledgement counter, returns
that byte, then feeds the byte to the protocol parser. A short blocking UART
transmit in main is acceptable for one acknowledgement at 115200 baud and
keeps interrupt work bounded.

`app_buttons` converts EXTI edges into pending button events. Main samples the
pin after a 20 ms debounce interval and adjusts hour, minute, or second.

`dht11` uses PC13 open-drain output to issue the start pulse and dual-edge EXTI
with DWT timestamps to capture the response and 40 data pulses. A nonblocking
state machine waits 2100 ms after reset and after every completed exchange.
The checksum is calculated over raw bytes 0 through 3. A successful exchange
replaces the last valid raw reading; a failed exchange increments statistics
and leaves the last valid raw reading intact.

`app_display` owns the LCD layout and redraw rules. Date rows are cleared
before redraw so a shorter weekday cannot leave stale pixels.

## Interfaces

```c
typedef struct {
  uint16_t year;
  uint8_t month;
  uint8_t day;
  uint8_t weekday;
  uint8_t hour;
  uint8_t minute;
  uint8_t second;
} AppDateTime;

typedef enum {
  APP_PROTOCOL_PENDING,
  APP_PROTOCOL_ACCEPTED,
  APP_PROTOCOL_REJECTED
} AppProtocolResult;

void AppProtocol_Init(AppProtocol *parser);
AppProtocolResult AppProtocol_Consume(AppProtocol *parser, uint8_t byte,
                                      AppDateTime *accepted);
uint8_t AppProtocol_DaysInMonth(uint16_t year, uint8_t month);

void AppClock_Reset(AppClock *clock);
void AppClock_Get(const AppClock *clock, AppDateTime *snapshot);
void AppClock_Set(AppClock *clock, const AppDateTime *value);
void AppClock_TickOneSecond(AppClock *clock);
void AppClock_Adjust(AppClock *clock, uint8_t field);

void AppUart_Init(void);
void AppUart_RxIRQ(uint8_t byte);
void AppUart_ErrorIRQ(void);
uint8_t AppUart_Pop(uint8_t *byte);

void AppButtons_EdgeIRQ(uint16_t pin);
void AppButtons_Task(AppClock *clock);

void AppDisplay_Init(void);
void AppDisplay_Update(const AppDateTime *now, uint32_t dht_attempts,
                       uint8_t dht_status, const DHT11_State *dht);
```

## Protocol

The wire order is year offset from 2000, month, day, weekday, hour, minute,
second. Ranges are year 0-99, month 1-12, day 1 through the actual month
length, weekday 1-7, hour 0-23, minute 0-59, second 0-59. Leap years use the
Gregorian rule. The weekday is validated only for range; it is not recomputed
from the date.

Valid example `1A 0B 1C 06 09 29 21` becomes 2026-11-28 Saturday 09:41:33.
Invalid complete packets generate seven acknowledgement bytes but no clock
change. The parser does not attempt byte resynchronization after a malformed
packet; a board reset is the documented recovery method.

## Concurrency and Failure Handling

- USART receive interrupt: push one byte and rearm reception.
- USART callback never draws to the LCD.
- Main: one queue pop per loop, ACK, parse, DHT task, debounce, and display.
- TIM6 interrupt: increment time only.
- TIM7 interrupt: scan one digit only.
- PC13 interrupt: stamp one DHT edge only.
- Accepted packet commit uses PRIMASK save/disable/restore around the copy.
- Queue overflow and UART errors are counted; a deliberately dropped byte
  never produces a false acknowledgement.
- DHT failure status 1 means timeout, 2 means invalid pulse width, and 3 means
  checksum failure. Existing valid readings remain visible after any failure.

## LCD Layout

The panel is 320 by 240 in landscape. The title is centered at y=24 using
16-pixel text. The time is centered at y=64 using 32-pixel text. The date and
weekday are centered at y=100 using 16-pixel text. A blue lower panel starts
at y=120. Temperature and humidity use white 24-pixel text on blue. DHT status
uses 16-pixel text at the bottom. Date and lower-panel lines are padded or
cleared before redraw.

## Verification

Host tests with MinGW GCC cover the seven-byte sample, invalid month, invalid
day, invalid weekday, leap years, seconds rollover, button adjustment, and
partial-frame behavior. Keil must build the integrated project with zero
errors and produce AXF/HEX output. With the board attached on COM6, the test
sequence covers reset display, valid clock, invalid packets, weekday update,
continued ticking, 40 packet repetitions, buttons, and independent run.
Manual-only actions, such as physical button presses or forced sensor failure,
are recorded separately from automated results.

## Scope Boundaries

There is no RTC, no retained date across power loss, and no automatic date
advance at midnight. No frame header, checksum, sequence number, or automatic
byte resynchronization is added. These exclusions match the required basic
version.
