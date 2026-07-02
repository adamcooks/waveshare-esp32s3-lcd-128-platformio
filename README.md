# Waveshare ESP32-S3-LCD-1.28 (Non-Touch)

## PlatformIO + Arduino Framework — Validated Configuration Reference

This document captures working, validated settings for the **non-touch**
Waveshare ESP32-S3-LCD-1.28 (product page: `waveshare.com/esp32-s3-lcd-1.28.htm`),
derived from hands-on debugging. It is the non-touch companion to the
touch-version reference at
`github.com/adamcooks/waveshare-esp32s3-touch-lcd-128-platformio`.

The official Waveshare wiki covers MicroPython and Arduino IDE but lacks
PlatformIO-specific configuration, and does not clearly document how the
non-touch board differs from the touch version. These settings were confirmed
working on hardware.

---

## TL;DR — the two things that cost the most time

1. **Use Waveshare's own display driver, NOT LovyanGFX.** LovyanGFX's built-in
   `Panel_GC9A01` driver toggles CS per-transaction and sends a generic GC9A01
   init sequence. This board's panel needs **CS held low permanently** and a
   **custom Waveshare init sequence**. With LovyanGFX the board boots cleanly,
   `lcd.init()` returns, the sketch loops — but the screen stays black with only
   the backlight on. Swapping to Waveshare's `LCD_1in28` + `GUI_Paint` driver
   (from their demo zip) fixed it immediately. See "Display driver" below.

2. **The non-touch board uses different pins than the touch version.** RST and
   backlight both moved, and MISO is gone. See "Pin map" below.

---

## Board Overview

| Item    | Detail                                        |
| ------- | --------------------------------------------- |
| MCU     | ESP32-S3R2, dual-core LX7, 240MHz             |
| Display | 1.28" round IPS, 240×240, GC9A01A driver, SPI |
| Touch   | NONE (this is the non-touch variant)          |
| IMU     | QMI8658, 6-axis, I2C                          |
| Flash   | 16MB external                                 |
| PSRAM   | 2MB                                           |
| USB     | CH343P USB-to-UART, Type-C                    |
| Battery | MX1.25 2-pin, 3.7V LiPo, onboard charging     |

---

## Working platformio.ini

```ini
[env:esp32s3]
platform = espressif32 @ 6.4.0
framework = arduino
board = esp32-s3-devkitc-1
monitor_speed = 115200
upload_speed = 115200
board_build.flash_mode = dio

; No lib_deps — the display driver is Waveshare's own source files,
; compiled directly from src/. See "Display driver" below.
```

### Critical notes (same as touch version — board-family level)

- `platform = espressif32 @ 6.4.0` — pin this version. Later versions cause a
  crash-loop on boot before `setup()` runs. Symptom: serial shows repeated ROM
  bootloader output, never reaches user code.
- `board = esp32-s3-devkitc-1` — use devkitc-1, not devkitm-1.
- `board_build.flash_mode = dio` — board boots in DIO mode, not QIO.
- Do NOT set `board_build.psram_type`, `board_build.arduino.memory_type`, or
  `board_build.partitions` — any of these causes a boot crash on this framework
  version.

---

## Pin map (non-touch)

Confirmed from Waveshare's own `DEV_Config.h` in the non-touch demo package.
**Bold** = differs from the touch version.

| Function  | GPIO (non-touch) | GPIO (touch) |
| --------- | ---------------- | ------------ |
| SPI MOSI  | 11               | 11           |
| SPI SCLK  | 10               | 10           |
| SPI MISO  | **-1 (none)**    | 12           |
| CS        | 9                | 9            |
| DC        | 8                | 8            |
| RST       | **12**           | 14           |
| Backlight | **40**           | 2            |
| I2C SDA   | 6                | 6            |
| I2C SCL   | 7                | 7            |
| Battery ADC | 1              | 1            |

Notes:
- On the non-touch board, **GPIO12 is reused as the display RST pin**, so there
  is no MISO line on the SPI bus (the display is write-only anyway).
- Backlight moved from GPIO2 (touch) to **GPIO40** (non-touch). Wrong backlight
  pin = backlight-only-then-dark behavior that can look like a display fault.

---

## Display driver — use Waveshare's, not LovyanGFX

The port to LovyanGFX did NOT work on this panel (backlight on, black screen,
sketch running normally). Root cause, confirmed by reading Waveshare's driver
source:

- Waveshare's `LCD_1IN28_Reset()` asserts CS low once and **leaves it low** —
  every per-command CS toggle in their code is commented out. LovyanGFX toggles
  CS per transaction.
- Waveshare sends a **custom GC9A01 init sequence** (the `0xEF / 0xEB / 0x84…`
  register block) that differs from LovyanGFX's generic `Panel_GC9A01` init.

### Files to copy from the Waveshare demo into `src/`

From `ESP32-S3-LCD-1.28-Demo.zip` (non-touch), Arduino demo folder:

- `DEV_Config.cpp` / `DEV_Config.h`  — SPI/GPIO/I2C hardware layer, pin defines
- `LCD_1in28.cpp` / `LCD_1in28.h`    — panel driver + init sequence
- `GUI_Paint.cpp` / `GUI_Paint.h`    — drawing primitives
- `Debug.h`                          — included by DEV_Config
- `fonts.h`                          — included by GUI_Paint
- `font8.cpp`, `font12.cpp`, `font16.cpp`, `font20.cpp`, `font24.cpp` — font data

Do **not** copy the demo's `.ino`, `ImageData.*`, `LCD_Test.h`, or `QMI8658.*`.
Add your own `main.cpp` (see `src/main.cpp` in this repo for a working test).

### SPI settings Waveshare uses (from DEV_Config.cpp)

- `SPIClass(VSPI)` — on ESP32-S3, `VSPI` is `#define`d to `FSPI` (= SPI2)
- `SPISettings(80000000, MSBFIRST, SPI_MODE0)` — 80MHz, mode 0, standard 4-wire

---

## GUI_Paint gotcha at 16-bit color

`Paint_SetScale(65)` selects 16-bit RGB565 mode. In this mode `Paint_Clear()`
has an address-overrun bug (it iterates `X < WidthByte` but writes at `X*2`,
walking past the row). For full-screen fills use the driver's own
`LCD_1IN28_Clear(color)` instead, which fills the framebuffer AND pushes it to
the panel in one call. Use `GUI_Paint` only for the shapes/text drawn on top,
then push with `LCD_1IN28_Display(BlackImage)`.

The framebuffer global must be named `BlackImage` (the driver declares it
`extern`); define it in your sketch and allocate `240 * 240 * 2` bytes.

---

## Uploading / flashing

- **Upload speed:** 115200 confirmed reliable. 921600 corrupted mid-write
  ("Serial data stream stopped"); 460800 untested but likely fine.
- **Manual download mode** (needed when auto-download fails, e.g. after a
  half-written flash): hold **BOOT**, tap **RESET**, release **BOOT**. Then
  upload. After flashing in manual mode, tap **RESET** once to run the sketch.
- Board uses the CH343P auto-download circuit, so a clean board usually flashes
  without the button dance.

---

## Common Pitfalls

| Symptom                          | Cause                                   | Fix                                              |
| -------------------------------- | --------------------------------------- | ------------------------------------------------ |
| Crash loop before setup()        | Wrong platform version / mem settings   | espressif32 @ 6.4.0, remove psram/partition opts |
| Backlight on, black screen       | LovyanGFX generic GC9A01 driver         | Use Waveshare LCD_1in28 driver                   |
| Backlight on at boot, dark after | Wrong backlight pin                     | Backlight is GPIO40 on non-touch, not GPIO2      |
| Upload dies mid-write            | Baud too high for CH343P                 | upload_speed = 115200                            |
| Auto-download fails              | Half-written flash / unstable USB       | Manual BOOT/RESET download mode                  |
| Full-screen fill garbled at 16bit| Paint_Clear() overrun at Scale=65       | Use LCD_1IN28_Clear() for fills                  |

---

*Validated on hardware, ESP32-S3-LCD-1.28 non-touch, CH343P USB-UART.*
*Platform: espressif32 @ 6.4.0, Arduino framework, Waveshare LCD_1in28 driver.*
