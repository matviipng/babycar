# BabyCar — build from scratch

Step by step: from a ride-on car with its stock electronics to the first drive. No programming needed. You need basic soldering and a multimeter.

[Русский](BUILD.ru.md) · [Back to the overview](../README.md)

> An adult drives with a gamepad or a phone. The child is only a passenger. Read [Safety](../README.md#safety) before the first drive.

## What you get

- In the car: an **ESP32** (the brain), **3 BTS7960 drivers** (left wheel, right wheel, steering), **4 D4184 modules** (lights).
- On the dashboard: a **CYD 2.8" touch display**. It runs the Wi-Fi for the phone and shows speed, battery and lights.
- Control: a **PS5 DualSense** gamepad or a phone.
- The stock board is not needed any more. The battery, power switch, charging socket and motors stay.

You need a **12 V car with a remote**: it already has a steering motor. Without one the car drives, but cannot steer.

## Step 1. Buy

Parts with quantities: see the [overview](../README.md#parts).

Tools:
- soldering iron, solder, heat shrink;
- multimeter;
- WAGO connectors (3 and 5 wires), crimp ring terminals;
- wire: 14 AWG for power (battery, drivers, motors), 22–24 AWG for signals, female-female jumper wires for the ESP32 and drivers;
- a computer with a USB cable, needed **once** for the first flash;
- a 3D printer is optional, for the cases ([cases/](../cases/)).

## Step 2. Flash the boards (on the table, before installing)

Each board is flashed once over USB. After that, updates come from the phone or by themselves over the internet.

1. Download two files from [Releases](https://github.com/matviipng/babycar/releases/latest):
   - `babycar-car-…-full.bin` for the car ESP32;
   - `babycar-display-…-full.bin` for the display.
2. On a computer, open Espressif's official web flasher in **Chrome** or **Edge**: https://espressif.github.io/esptool-js/
3. Plug in the **car ESP32** with USB. Press **Connect**, pick the port.
   - No port: install the USB driver, **CP210x** or **CH340** (depends on the USB chip on the board).
   - Does not connect: hold **BOOT** on the board, press Connect, release BOOT when it starts connecting.
4. Leave **Flash Address** at `0x0`, choose `babycar-car-…-full.bin`, press **Program**. Wait for "Done".
5. Unplug it. Flash the **display** the same way with `babycar-display-…-full.bin`.
   - The display has BOOT and RST on the back. If it does not connect: hold BOOT, press and release RST, release BOOT, then Connect.

Check: powered from USB, the display shows crosses for touch calibration. The flash worked.

## Step 3. Take the car apart

1. **Disconnect the battery negative.** Work only with the power off.
2. Remove the seat or the cover over the electronics.
3. **Take photos** of the stock board and every wire going to it.
4. Find and label the wires:
   - two rear motors (2 wires each);
   - the steering motor (2 wires);
   - battery plus and minus, power switch, charging socket;
   - lights, if any.
5. Disconnect the stock board and put it away. Keep it in case you want to go back.

If both rear motors share one cable, split them: each wheel needs its own driver, or the car cannot turn smoothly.

## Step 4. Power (thick wires)

The full diagram with every pin is in [WIRING.ru.md](WIRING.ru.md) (Russian; the tables below cover the essentials).

1. **Main fuse.** Battery plus → car power switch → **25 A** fuse or breaker → common "+12 V" point.
2. **Minus.** Battery minus → common "minus" point.
3. **Three BTS7960 drivers.** Screw terminals on each:

| Driver terminal | Goes to |
|---|---|
| B+ | +12 V |
| B− | minus (thick wire, secure) |
| M+ and M− | the two wires of its motor |

   Which motor wire goes on M+ does not matter: calibration fixes the direction later.
   Important: **B− must never come loose** while the thin GND is still connected, or motor current flows through the thin wires and burns the board.
4. **Buck converter for the ESP32** (MP1584): IN+ from +12 V, IN− from minus. **Set the output to exactly 5.0 V before connecting the ESP** (turn the trimmer, measure).
5. **Buck converter for the display**: a separate one, IN+ from battery plus through a **1 A** fuse, IN− to minus. Output 5.0 V too.

## Step 5. ESP32 and signal wires

The ESP32 runs from its buck converter: OUT+ → **VIN**, OUT− → **GND**.

Motors (left side of the board). Which pair goes to which motor does not matter: calibration sorts it out.

| ESP32 | Goes to |
|---|---|
| D26 and D25 | RPWM and LPWM of the left wheel driver |
| D33 and D32 | RPWM and LPWM of the right wheel driver |
| D14 and D27 | RPWM and LPWM of the steering driver |
| D4 | R_EN and L_EN of **all three** drivers (6 wires in one WAGO) |
| 3V3 | VCC of all three drivers |
| GND | GND of all three drivers |

Required: a **10 kΩ resistor between D4 and GND**. It keeps the motors off while the ESP boots. Without it the car may jerk at power-on.

Lights (right side of the board):

| ESP32 | Goes to |
|---|---|
| D23, D19, D21, D22 | PWM (TRIG) input of the D4184 modules, one each |
| GND | GND (TRIG−) of all modules |

D4184 module: DC+ from +12 V through a **3 A** fuse, DC− to minus, OUT+ and OUT− to its strip or lamps. **Never connect OUT− to battery minus.** Intended: 1 front strips (DRL), 2 orange turn signals (hazard), 3 rear tail and brake, 4 high beam. Mixed up? Light calibration fixes it.

Tip: a 1 kΩ resistor on each signal wire at the ESP. If 12 V ever touches it, the resistor burns, not the board.

## Step 6. Display

| Car ESP32 | Display, CN1 connector |
|---|---|
| D17 (TX2) | IO22, through a 4.7 kΩ resistor |
| D16 (RX2) | IO27, through a 4.7 kΩ resistor |
| GND | GND |

- **Do not connect** 3.3 V on CN1.
- Display power: its buck converter output → VIN and GND of connector P1. **Never 12 V to the display.**
- Battery level on the display: battery plus → 47 kΩ → **IO35** (connector P3) → 10 kΩ → GND.
- The display connectors are small Molex PicoBlade 1.25 mm (sold as "Micro JST 1.25").

## Step 7. Check before installing the ESP

So nothing burns. More in section 5 of [WIRING.ru.md](WIRING.ru.md).

1. **Power off, ESP out.** Beep-test every driver: nothing between B+, B−, M+, M− may beep. A beep means a dead driver.
2. **Power on, ESP still out.** At the ESP socket: VIN = 5.0 V, every signal wire = 0 V. 12 V or 5 V on a signal wire: **do not insert the ESP**, find the short.
3. Nothing may spin without the ESP.
4. Power off, insert the ESP, power on.

## Step 8. First setup

**Lift the car so the driven wheels hang in the air.** Keep it lifted until the last step.

Power on. The display guides you:

1. **Crosses**: tap the centre of each (touch calibration).
2. **Language**: tap a flag.
3. **Where to set up**: on the display or on the phone. The phone is easier: point the camera at the code, the phone joins the car Wi-Fi, open **192.168.4.1**.
4. **Child's name**, shown on the screen.
5. **Home Wi-Fi**, so the display can find updates. You can skip it.
6. **Control**: gamepad or phone. For the gamepad: press "Pair", then hold **Create + PS** on the gamepad until it flashes.
7. **Wheels and steering**: tap a wheel or the steering, press "Test", it spins for 1.5 s. Answer where it went. If it is reversed, the car remembers and fixes it. "Save".
8. **Lights**: each output blinks in turn, tap what lit up.
9. **STOP check**: give throttle, then press **Options** on the gamepad: the wheels must stop. Throttle again and **switch the gamepad off** (hold PS for 10 s): the wheels must stop too.

Only if both worked, put the car on the ground.

Every step can be done again later: display → Settings.

## Everyday use

**Start.** Turn on the power switch. Hold **ENGINE START** on the display for 2 seconds. A light show plays, then the dashboard opens. The car is in STOP.

**Drive.** Press **Options** on the gamepad: START. R2 throttle, L2 brake and reverse, left stick steering. All buttons: see the [overview](../README.md#gamepad).

**Stop.** **Options** is STOP, the motors brake. Lost gamepad: STOP by itself.

**Switch off.** "Off" at the bottom of the display → "Switch off". After 20 minutes untouched the car switches off by itself.

**Phone.** "Wi-Fi" at the bottom of the display → "Turn on Wi-Fi": the network runs for 15 minutes. Network **BabyCar**, the password is on the display. Open **192.168.4.1**: settings, calibration, log, trips, START ENGINE / ENGINE OFF and STOP.

**Driving from the phone** (no gamepad). Display → Settings → Gamepad → "Drive from the phone" (or on the site: Settings → "Control with"). Hold the phone sideways: steering left, throttle right. Speed from the phone is limited to half. Wi-Fi lost: the car brakes by itself.

**Charging.** Plug in the charger: the display shows the charging screen. Unplugged: press "CHARGER OFF". **Never drive while charging.**

## Updates

- **By themselves over the internet.** Enter your home Wi-Fi (display → Settings → Screen → "Wi-Fi and updates"). At start-up the display checks GitHub, downloads and asks. Installs only in STOP.
- **From the phone.** Download the new `.bin` files (not `full`) from [ota/](../ota/). On the phone: BabyCar Wi-Fi → **192.168.4.1/update**, login `admin`, password = the car network password. Pick both files at once → "Update now".
- All settings, calibrations and the paired gamepad survive updates.

## Troubleshooting

| What you see | What to do |
|---|---|
| Display: "The car does not answer" | Check D17/D16/GND to the display and the ESP power (VIN = 5 V). |
| Gamepad does not connect | Display → Settings → Gamepad → "Pair", hold Create + PS on the gamepad. |
| A wheel spins the wrong way | Redo wheel calibration: Settings → Calibration. |
| Wrong light comes on | Light calibration: Settings → Calibration. |
| The car jerks at power-on | Missing 10 kΩ resistor from D4 to GND. |
| The phone does not see BabyCar | "Wi-Fi" at the bottom of the display → "Turn on Wi-Fi". |
| Stalls on a hill | Service → Log shows battery drops. Check the charge and the wire gauge. |

Questions and bugs: [Issues](https://github.com/matviipng/babycar/issues).
