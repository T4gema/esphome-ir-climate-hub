# ESPHome IR climate hub

[![Build](https://github.com/T4gema/esphome-ir-climate-hub/actions/workflows/build.yml/badge.svg)](https://github.com/T4gema/esphome-ir-climate-hub/actions/workflows/build.yml)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)

Turn a cheap Tuya IRC02 infrared blaster into a **fully local** air conditioner controller, room sensor and
universal remote. An ESP32 takes over the LEDs and the receiver of the Tuya board, whose own WiFi chip is switched
off. No cloud, no app, no account, and it works without Home Assistant too.

| Case (3D model) | Real hardware on the printed frame |
|---|---|
| ![Case](images/case.png) | ![Assembled frame](images/assembled-frame.jpg) |

## What it does

- **Controls the air conditioner** over IR and follows the original remote, so the state stays in sync.
- **Learns any other remote from the browser**: TV, soundbar, fan, lights. No YAML, no recompiling.
- **Measures temperature and humidity** with an SHT41. Optional: VOC (SGP40/41), PM2.5 (IKEA VINDRIKTNING).
- **On-device thermostat and dehumidifier**: target, tolerance, minimum time between changes, sensor watchdog.
  Off by default.
- **One power cable**, one ESP32, a parametric 3D-printed case that needs no supports.

![Remotes page](images/web-remotes.png)

*The Remotes tab, with example devices.*

## Just want the components?

Both work in your own ESPHome project, without this hardware:

```yaml
external_components:
  - source: github://T4gema/esphome-ir-climate-hub@main
    components: [ir_remotes, haier_tundra]
```

- **`ir_remotes`** adds the "Remotes" tab to the ESPHome web server. It needs an ESP32 with `esp-idf`,
  `web_server`, a `remote_receiver` and a `remote_transmitter`: see [`packages/ir_remotes.yaml`](packages/ir_remotes.yaml).
  It replaces the page at `/`; the original one is in the first tab. Codes are sent at 38 kHz.
- **`haier_tundra`** is a patched copy of the ESPHome component. Its messages match the ones of the
  original YR-HD01 remote: the stock component always declares the POWER button, this copy declares the button that
  matches the change. **Whether this is needed is not confirmed yet.** Changes made while our unit was running were
  ignored before, but the IR signal was also weak at the time. A side-by-side test is planned; try the stock component
  first. Based on ESPHome 2026.11.3.

## Project status

This is a young project, built and used by one person. What has been tried and what has not:

| Part | Status |
|---|---|
| SHT41, web page, WiFi updates | Working on real hardware |
| Haier control: on/off, mode, temperature | Working on real hardware, at 2.6 m |
| Learning and sending a TV remote | Working on real hardware |
| Printed frame with the boards mounted | Printed and fits; `tuya_holes_cc` then raised by 0.5 mm, not reprinted |
| Case body with IR grilles | Designed, **not printed yet**. An earlier body with small holes blocked the IR |
| Climate automation | Compiles, **not tried on the air conditioner yet** |
| MQTT, guest network, SGP4x, VINDRIKTNING | Compile or validate, **not tried on hardware yet** |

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
[ESPHome IR climate platform](https://esphome.io/components/climate/climate_ir/). Do not learn an air conditioner in
the Remotes tab: each of its buttons sends all the settings at once.

**Temperature reads high?** The ESP32 warms the case. After an hour with the case closed, compare it with a
thermometer and set "Temperature correction" on the web page. Humidity is adjusted to match.

## 3D-printed case

STL files in [`case/stl/`](case/stl/), STEP in [`case/case.step`](case/case.step). Designed for 0.20 mm layers and no supports.

| Part | How to place it |
|---|---|
| `body.stl` | upside down, roof on the plate (about 1.5 h, 52 g of PLA) |
| `frame.stl` | lying on its back |
| `usb-insert-*.stl` | wide flange on the plate. Three sizes, you need **one** |

![Assembly](images/assembly.png)

1. Put the M2 nuts under the Tuya shelf and screw down the Tuya board: LEDs up, USB to the rear.
2. Stand the ESP32 against its two posts, pins to the rear, and hold it with a cable tie.
3. Tie the SHT41 behind the front slots, away from the ESP32.
4. Bend the IR LEDs slightly towards the air conditioner. This made the difference between working and not working.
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

[GPL-3.0](LICENSE). `components/haier_tundra` is a modified copy of the
[ESPHome](https://github.com/esphome/esphome) component by @fauxpark and the ESPHome contributors, under the
[ESPHome license](components/haier_tundra/LICENSE-ESPHOME): GPLv3 for the C++ files, MIT for the Python files.

Not affiliated with Tuya, Haier, IKEA or ESPHome. You modify your hardware at your own risk.
