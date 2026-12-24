# ESPHome IR climate hub

[![Build](https://github.com/T4gema/esphome-ir-climate-hub/actions/workflows/build.yml/badge.svg)](https://github.com/T4gema/esphome-ir-climate-hub/actions/workflows/build.yml)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)

Turn a cheap Tuya IRC02 infrared blaster into a **fully local** air conditioner controller, room sensor and
universal remote. An ESP32 takes over the LEDs and the receiver of the Tuya board, whose own WiFi chip is switched
off. No cloud, no app, no account, and it works without Home Assistant too.

| Finished hub | Inside |
|---|---|
| ![Finished hub](images/hub-closed.jpg) | ![Boards on the printed frame](images/assembled-frame.jpg) |

## What it does

- **Controls the air conditioner** over IR and follows the original remote, so the state stays in sync.
- **Learns any other remote from the browser**: TV, soundbar, fan, lights. No YAML, no recompiling. Buttons are laid out
  like a real remote, and with several devices each one opens and closes.
- **Measures temperature and humidity** with an SHT41. Optional: VOC index (SGP40/41).
- **On-device thermostat and dehumidifier**, together or separately, with a line that says what it is doing and why.
- **7-day chart** of temperature and humidity, kept on the board: tap one of the two values to open it.
- **Off timer and on timer**, for example off in 1 hour and warm again in the morning.
  Off by default.
- **Tells you how the room feels**: ideal ranges for the season, dew point, next sunrise and sunset.
- **One power cable**, one ESP32, a parametric 3D-printed case that needs no supports.

| Dashboard | Remotes tab |
|---|---|
| ![Dashboard](images/web-dashboard.png) | ![Remotes page](images/web-remotes.png) |

*Both with example data.*

## Just want the Remotes page?

The `ir_remotes` component works in your own ESPHome project, without this hardware:

```yaml
external_components:
  - source: github://T4gema/esphome-ir-climate-hub@main
    components: [ir_remotes]
```

It adds the "Remotes" tab to the ESPHome web server. It needs an ESP32 with `esp-idf`, `web_server`, a `remote_receiver`
and a `remote_transmitter`: see [`packages/ir_remotes.yaml`](packages/ir_remotes.yaml). It replaces the page at `/`; the
original one is in the first tab, in one column with sections that open and close with a tap. Codes are sent at 38 kHz.

## Project status

This is a young project, built and used by one person. What has been tried and what has not:

| Part | Status |
|---|---|
| SHT41, web page, WiFi updates | Working on real hardware |
| Haier control: on/off, mode, temperature, fan speed, swing | Working on real hardware at 2.6 m, case closed: 10 of 10 single messages received with three LEDs aimed at the unit |
| Learning and sending a TV remote | Working on real hardware |
| Printed frame with the boards mounted | Printed, and the boards fit. The published file has the two Tuya mounting holes 0.5 mm further apart than the printed one; that small change has not been test-printed yet |
| Case body with IR grilles | Printed in black PLA and working with its right side towards the air conditioner. Aim matters, see step 4 |
| Climate automation | Heating, holding the target, drying and switching off tried on a real air conditioner for a day. **Cooling only simulated so far** |
| Timers | Off and on timer tried on a real air conditioner |
| MQTT, guest network, SGP4x | Configuration validated, **not tried on hardware yet** |

## Parts

| Part | Notes |
|---|---|
| ESP32 DevKit, 30 pins | ESP32-WROOM-32 |
| Tuya IRC02 IR blaster | with the **CB3S** WiFi module; other revisions may differ |
| SHT41 breakout | SHT40 and SHT45 work too |
| Resistor, about 1.5 kΩ | pull-up for the receiver (1.44 kΩ used here) |
| 5 V 2 A supply and micro-USB cable | |
| 4 × M2x10 screws and M2 nuts, cable ties, Dupont wires | the longest wire is about 8 cm |
| SGP40 or SGP41 breakout | optional |

## Wiring

> [!WARNING]
> Work with the power unplugged, and check every Tuya point with a multimeter **before** soldering: your board may
> be a different revision. The receiver output must not exceed 3.3 V.

![Schematic](images/schematic.png)

[Schematic as PDF](kicad/ir-climate-hub.pdf) · KiCad 10 project in [`kicad/`](kicad/)

![Tuya solder points](images/tuya-solder-points.jpg)

| Wired up | Tuya board on the frame |
|---|---|
| ![Wiring](images/wiring-photo.jpg) | ![Tuya board mounted](images/tuya-mounted.jpg) |

| # | Tuya point | Goes to |
|---|---|---|
| 1 | `5V` hole | ESP32 VIN |
| 2 | `GND` hole | ESP32 GND |
| 3 | IR receiver, top pin (signal) | ESP32 GPIO26 |
| 4 | lower side of R12, shared with R6, R8 and R10 | ESP32 GPIO25 |
| 5 | CEN, first pin of the CB3S next to the antenna | GND **on the Tuya board** |

The resistor goes on the Tuya board, between the top pin (signal) and the bottom pin (3.3 V) of the receiver. Do not
touch the middle pin (GND). Without it, the switched-off CB3S pulls the signal too low.

| SHT41 / SGP4x | ESP32 |
|---|---|
| VIN / VCC | **3V3**, not VIN |
| GND | GND |
| SCL | GPIO22 |
| SDA | GPIO21 |

**Checks, unpowered:** GND to the middle pin of the receiver beeps; the lower sides of R6, R8, R10 and R12 beep
together, but not with GND or 5V.
**Checks, Tuya powered alone:** about 5 V on point 1; about 3.3 V on points 3 and 5.

> [!CAUTION]
> Power everything from the **Tuya micro-USB only**. Never plug in the ESP32 USB at the same time. To flash over USB,
> disconnect wire 1 first.

## Firmware

```bash
git clone https://github.com/T4gema/esphome-ir-climate-hub
cd esphome-ir-climate-hub
pip install esphome==2026.11.3
cp secrets.example.yaml secrets.yaml     # then fill it in
openssl rand -base64 32                  # paste the result into ota_key
esphome run ir-climate-hub.yaml
```

Then open `http://<board IP>` and log in with `web_username` and `web_password`. Later updates go over WiFi.

Features are modules in [`packages/`](packages/): enable them by uncommenting a line in
[`ir-climate-hub.yaml`](ir-climate-hub.yaml). For Home Assistant, uncomment the `api:` block:
it uses the same key as the updates, `ota_key`.

**Another air conditioner?** Press a few buttons on your remote and read the ESPHome log, which names the protocols it
recognises. Then replace `haier_tundra` in [`packages/infrared.yaml`](packages/infrared.yaml) with the matching
[ESPHome IR climate platform](https://esphome.io/components/climate/climate_ir/). If yours has no fan or swing control,
remove the matching menu from the same file. Do not learn an air conditioner in
the Remotes tab: each of its buttons sends all the settings at once.

**Temperature reads high?** The ESP32 warms the case. After an hour with the case closed, compare it with a
thermometer and set "Temperature correction" on the web page. Humidity is adjusted to match.

### Climate automation

| Setting | What it does |
|---|---|
| Temperature automation | Heat: starts below target − tolerance. Cool: starts above target + tolerance. At the target the unit stays on and holds it, which suits inverters, and is switched off only 1° past it |
| Humidity automation | dries above the maximum, down to 5 points below it, with the unit set 4° below the room |
| Minimum pause | shortest time between two mode changes, to spare the compressor. It also applies after a restart of the board |

While heating or cooling, the setpoint of the unit moves by itself, 1° at a time and at most every 20 minutes, until the room
matches the target. With both on, temperature comes first. Drying cools the room, so it never runs below target − tolerance. If the sensor stops
answering, the automation switches off what it had turned on. Turning the two switches off stops the automation, **not** the
air conditioner.

> [!NOTE]
> IR is one-way: if an "off" message is lost, the page shows OFF while the unit keeps running. Check the aim (step 4 below)
> before leaving it unattended.

The decisions are in [`packages/climate_automation.h`](packages/climate_automation.h), tested on a PC by the programs in
[`tests/`](tests/).

### Timers

| Timer | When it expires | Times |
|---|---|---|
| Off timer | switches off the air conditioner **and** both automations | 30 minutes to 8 hours |
| On timer | enables the automations you choose; they turn the unit on only if the room needs it | 30 minutes to 12 hours |

They work together: for example off in 1 hour and on in 8. They need no WiFi and go on after a power cut. If you switch everything
off by hand, the off timer cancels itself. The **?** next to each one explains it on the page.

### If the WiFi goes down

The board keeps working: the automation does not need the network. After about 90 seconds without the router it also opens **its own
WiFi network**, so you can still use the web page:

1. On your phone, join the network **`ir-climate-hub`** (the `node_name` in [`ir-climate-hub.yaml`](ir-climate-hub.yaml)). The password is
   the `ap_password` you chose in `secrets.yaml`.
2. If the phone warns that there is no internet, stay connected. If the page does not open, turn mobile data off for a moment.
3. Open **`http://192.168.4.1`** (not `https`) and log in with your usual `web_username` and `web_password`.

The board keeps looking for the router and the network disappears once it is connected again. Seeing that network means the board
cannot reach your WiFi: if the router is on, check `wifi_ssid`, `wifi_password` and the signal.

### Ideal ranges, sunrise and sunset

Set `timezone` and, below the equator, `southern_hemisphere` in [`ir-climate-hub.yaml`](ir-climate-hub.yaml), and your nearest
city in `secrets.yaml`. The ranges are general advice, not medical advice: sources and numbers are in
[`packages/comfort.h`](packages/comfort.h).

**Updating from an earlier version?** Add `latitude` and `longitude` to `secrets.yaml`, and `timezone` and
`southern_hemisphere` to the substitutions. The automation settings have new names, so set them again.

### Temperature and humidity chart

![Chart](images/web-history.png)

*Example data.* Tap Temperature or Humidity on the page, then choose 6 hours, 24 hours or 7 days. The board records 5-minute averages
even when the page is closed. The history always takes the same 8 KB: the oldest points leave as new ones arrive. It is saved every
30 minutes and before a restart, so a sudden power cut can lose up to the last half hour.

## 3D-printed case

STL files in [`case/stl/`](case/stl/), STEP in [`case/case.step`](case/case.step). Designed for 0.20 mm layers and no supports.

| Part | How to place it |
|---|---|
| `body.stl` | upside down, roof on the plate (about 1.5 h, 52 g of PLA) |
| `frame.stl` | lying on its back |
| `usb-insert-*.stl` | wide flange on the plate. Three sizes, you need **one** |

| Body and USB inserts | Right side, towards the air conditioner | From above |
|---|---|---|
| ![3D model](images/case.png) | ![Right side](images/hub-right-side.jpg) | ![Top view](images/hub-top.jpg) |

![Assembly](images/assembly.png)

1. Put the M2 nuts under the Tuya shelf and screw down the Tuya board: LEDs up, USB to the rear.
2. Stand the ESP32 against its two posts, pins to the rear, and hold it with a cable tie.
3. Tie the SHT41 behind the front slots, away from the ESP32.
4. Point the **right side** of the case (seen from the front, USB at the rear) towards the air conditioner. You may need to
   **gently bend the IR LEDs towards the device you want to control**, so that they look through the gaps in the grille.
   With one LED aimed, 18 of 20 messages arrived; with three, 10 of 10.
5. Slide two nuts into the columns of the body and close it with two screws from below.

**USB insert:** pick the smallest one your plug passes through without force, and push it in from the outside.

| Insert | Opening | Plug housing up to about |
|---|---|---|
| small | 9.5 × 5.5 mm | 9 × 5 mm |
| medium | 10.5 × 6.5 mm | 10 × 6 mm |
| large | 11.5 × 7.5 mm | 11 × 7 mm |

**Different board or screws?** Every size is a named parameter at the top of [`case/generate.py`](case/generate.py), such as
`tuya_holes_cc` for the distance between the mounting holes. `python3 generate.py tuya_holes_cc=42` writes
`case.json`, a script for the [SolidCraft](https://github.com/tangency-labs/solidcraft) CAD:
`solidcraft-cli run case.json --save case.sc`.

## Contributing

Reports are very welcome, especially: other Haier models and remotes, other IRC02 board revisions, and photos of your build.
Before posting a log or a file, remove your WiFi name, passwords and keys.

## License

[GPL-3.0](LICENSE).

Not affiliated with Tuya, Haier or ESPHome. You modify your hardware at your own risk.
