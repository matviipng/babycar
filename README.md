# BabyCar — ESP32 brain for a 12 V ride-on car

Replace the electronics of a kids' ride-on car with an ESP32, drive it from a PS5 **DualSense** gamepad, and get smooth acceleration, real braking, hill assist, lights and a touch-screen dashboard.

![Overview](docs/poster.png)

[Русский](README.ru.md) · [Українська](README.uk.md) · [Español](README.es.md)

The screen and the phone page speak Russian, Ukrainian, English and Spanish. Code comments are in Russian.

> **The parent drives, not the child.** This is a hobby project, not a certified product. Read [Safety](#safety) first.
> Unofficial fan project, not affiliated with Jeep, Sony or any other brand.

**[Build it from scratch — step-by-step guide](docs/BUILD.md):** from a stock ride-on car to the first drive. Ready-made firmware files, no programming needed.

![Display](docs/display.png)

![Driving from the phone](docs/phone.png)

## What it does

- **Smooth driving:** soft start, adjustable acceleration, motor braking that holds the car on a slope for up to 10 minutes.
- **Modes:** normal, autopilot (constant speed), hill climb, hill descent, SUPER (full power, empty car only).
- **Power steering** from the left stick, with stall protection for the steering motor.
- **Lights:** DRL, hazard lights, tail and brake lights, high beam. Brightness of each is adjustable.
- **Six start-up animations:** lights and screen play together.
- **Phone control without a gamepad:** steering on the left, throttle on the right, four modes. Limited to half power, and the car brakes by itself if Wi-Fi drops.
- **Guided first setup** on the display or on the phone. Almost every step can be skipped.
- **Dashboard:** speed, battery, lights, gamepad charge, with your child's name on it.
- **Phone page** over the car's own Wi-Fi: settings, calibration, diagnostics, trips, event log.
- **Settings backup** to one file, to restore or move to another car.
- **Updates:** from the phone (both files with one button), or downloaded over home Wi-Fi at start-up or at night. It always asks before installing.

## Parts

| Part | Qty | Purpose |
|---|---|---|
| ESP32 DevKit, 30 pin (ESP32-WROOM) | 1 | main controller |
| ESP32-2432S028R "CYD" 2.8" display | 1 | dashboard and Wi-Fi |
| BTS7960 (IBT-2) motor driver | 3 | left wheel, right wheel, steering |
| D4184 MOSFET module | 4 | lights |
| MP1584 step-down, 12 V → 5 V | 2 | one per ESP32 |
| 12 V battery (tested with 12 Ah AGM) | 1 | power |
| DualSense gamepad | 1 | control (recommended; a phone also works) |
| Main breaker or fuse, 25 A | 1 | protects the wiring (14 AWG) |
| Fuse 3 A / 1 A | 1 + 1 | lights / display |
| Resistors 10 kΩ / 47 kΩ / 4.7 kΩ | 2 / 1 / 2 | EN pull-down, battery divider, display link |
| microSD card (FAT32) | optional | in the display: logs and downloaded firmware. Updates also work without it |
| T10 bulbs, 12 V LED strip, WAGO connectors, wire | — | lights and wiring |

Wiring: [docs/WIRING.ru.md](docs/WIRING.ru.md). Printable cases: [cases/](cases/).

## Build and flash

Ready-made files and how to flash them without programming: see the [guide](docs/BUILD.md#step-2-flash-the-boards-on-the-table-before-installing). Below: building from source.

1. Install [arduino-cli](https://arduino.github.io/arduino-cli/) and Python 3.
2. Add these board index URLs: `https://espressif.github.io/arduino-esp32/package_esp32_index.json` and `https://raw.githubusercontent.com/ricardoquesada/esp32-arduino-lib-builder/master/bluepad32_files/package_esp32_bluepad32_index.json`.
3. Install the cores `esp32:esp32` (tested with 3.3.13) and `esp32-bluepad32:esp32` (4.1.0), and the library **LovyanGFX** (1.3.1).
4. Build from the project root: `bash tools/build.sh car` and `bash tools/build.sh disp`.
5. The first flash is over USB: add the port, for example `bash tools/build.sh car COM3`. Later updates go through the phone or home Wi-Fi.

If you publish your own firmware, make your own key with `python tools/release.py key` and change `OTA_URL` in `firmware/BabyCarDisplay/net.h`.

## First start

1. **Lift the driven wheels off the ground** and keep them up until the last step.
2. Touch the crosses on the display, then choose the language.
3. Follow the steps on the display: scan the code with your phone, enter the child's name and home Wi-Fi, choose gamepad or phone, calibrate wheels and lights. You can skip a step and come back later.
4. Motor wires can go to any driver input: the calibration sorts them out.
5. Check that **STOP** works, and that **switching off the gamepad (or the phone Wi-Fi) while driving** stops the car. Only then put it down.

## Gamepad

| Button | Action |
|---|---|
| R2 / L2 | forward / brake and reverse |
| Left stick | steering |
| Options | START / STOP (inside a mode: back to normal driving) |
| L1 | sharp brake |
| △ | autopilot |
| ↑ / ↓ | hill climb / hill descent |
| ↑ hold 5 s | SUPER, empty car only |
| ✕ in STOP | release the motor brake |
| R1 / hold 2 s | flash / toggle high beam |
| → / ← | DRL / hazard lights (← hold 1 s: all lights off) |

## Safety

- An adult drives and walks next to the car. Never leave a child in it alone.
- Prefer the gamepad: its signal is more reliable than phone Wi-Fi. With a phone, stay within a few steps of the car.
- Losing the gamepad signal for 0.5 s (phone: 0.6 s) stops the car with motor braking.
- Motor braking is **not a parking brake**. It needs power and lets go when the car sleeps or the battery is disconnected. On a slope, chock the wheels.
- Fit the fuses. Use wire thick enough for the fuse.
- Keep the 10 kΩ resistor from EN to ground: it keeps the motors off while the ESP32 starts.
- Do not drive while charging, and test on lifted wheels after every change.
- You build and use this at your own risk. See [LICENSE](LICENSE).

## Author and licence

Made by [matviipng](https://github.com/matviipng/babycar). GPL-3.0 with an attribution term: the author's name and the project link must stay in the code, on the display and on the phone page, also in devices you sell. Buyers must get the source code and this licence.

Third-party parts: [Bluepad32](https://github.com/ricardoquesada/bluepad32) (Apache-2.0), [LovyanGFX](https://github.com/lovyan03/LovyanGFX) (FreeBSD/MIT), Arduino-ESP32 (LGPL-2.1), fonts Roboto (SIL OFL 1.1) and DejaVu Sans, see `tools/fonts`.
