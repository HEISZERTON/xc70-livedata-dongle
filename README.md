# XC70 live-data dongle

A small dongle that reads live data from the car's high-speed CAN bus, either plugged into the OBD2 port or hard-wired behind the dash through its 4-pin header. An ESP32 talks to the bus through an SN65HVD230 transceiver, powered from the car's 12 V through a 5 V buck converter. Everything sits in a 3D-printed enclosure (about 69 x 46 x 25 mm) with the OBD2 plug sticking out 24 mm from one end.

> **Work in progress.** This project is still being built and tested. The files here will be updated as the hardware is assembled and the firmware is written and tested in the car, so expect changes.

| Top view (see-through) | Exploded view |
|---|---|
| ![Top view](images/top_view.png) | ![Exploded view](images/exploded_view.png) |

## The app

The ESP32 runs its own Wi-Fi hotspot and serves a live dashboard, so "the app" is just your phone's browser pointed at the dongle: no account, no cloud. It polls the Volvo modules the same way a factory tester does and turns the replies into numbers.

| Drive page | Gearbox page | Customizing a tile |
|---|---|---|
| <img src="images/app_drive.png" width="240" alt="Drive page: current gear, speed, RPM gauge, boost and ATF gauges, coolant bar"> | <img src="images/app_gearbox.png" width="240" alt="Gearbox page: gear, selector, ATF graph, gear ratio, torque, solenoid currents"> | <img src="images/app_customize.png" width="240" alt="Tile settings: value, style, size, label, scale and warning limits"> |

**Customizable.** Tap the pencil to edit. Every tile can show any value as a round gauge, bar, big number, graph or list row, in three sizes, with your own label, scale and warning limits (the tile turns red past them). Add, remove and reorder tiles, and add, rename, reorder or delete pages. The layout is saved on the phone, and Settings can copy it as text to move it to another phone or the head unit. Temperature, pressure and speed each have their own unit setting (°C or °F; psi, bar or kPa; km/h or mph), so metric with boost in psi works. It starts in °C, psi and km/h.

**What it shows.** Every value [vtl/volvo-ddd](https://github.com/vtl/volvo-ddd) reads on the high-speed CAN bus, about 45 in all:

- **Engine (ECM):** RPM, boost, absolute boost and ambient pressure, coolant and intake air temperature, throttle, mass air flow, short- and long-term fuel trims, fuel rail pressure, fuel pump duty, turbo control valve duty, ignition timing, inlet and exhaust VVT angles, engine fan duty, misfire counter, A/C pressure and compressor.
- **Gearbox (TCM, AW55):** current gear, gear selector (P R N D), ATF temperature, gear ratio, engine torque and torque reduction, SLT/SLS/SLU solenoid currents, S1 to S5 shift solenoids.
- **Haldex AWD (DEM):** all four wheel speeds (and speed from their average), Haldex oil temperature and pressure, pump and solenoid currents.

The "oil temperature" and "oil pressure" volvo-ddd reads are the **Haldex unit's** oil, not the engine's. Battery voltage and the climate values (cabin, evaporator, fan speed) are on the low-speed CAN bus, which this dongle doesn't connect to, so they show as unavailable.

The default pages are Drive, Engine, Gearbox, AWD and Diagnostics. Open `app/dashboard.html` in any browser to try it: away from the dongle it runs on simulated values.

**One data feed for every screen.** The dongle sends decoded values as JSON over a WebSocket (`ws://192.168.4.1/ws`), keyed by the ids in `app/signals.json`. The phone dashboard and a future head-unit app read the same feed. See [`app/FEED.md`](app/FEED.md).

## Software status

- **Dashboard:** done, running on simulated data (`app/dashboard.html`).
- **ESP32 firmware:** written and compiled, *not yet tested in the car* (`firmware/live_data/`). It reads the signals in `app/signals.json` over HS-CAN (TWAI on GPIO21/22, 500 kbps), serves the dashboard and streams the feed described in `app/FEED.md`.

## Roadmap

- **Stage 1 (now):** finish the enclosure, wire it up, write the ESP32 firmware, and get the phone dashboard showing real data from the car.
- **Stage 2 (later):** broadcast the live data to an aftermarket Android head unit (radio) running custom software, so the gauges show full-time on the dash screen instead of a phone. Because the ESP32 will serve its data over Wi-Fi, the head unit can join the same network and read the same data feed, either in the existing web dashboard or in a dedicated Android app.

## Credits

The Volvo CAN request bytes and module decoding this project relies on (every signal in `app/signals.json`, on the B5254T2 / AW55 drivetrain) were worked out by **[vtl/volvo-ddd](https://github.com/vtl/volvo-ddd)** ("VOLVO Driver Distraction Display"). Huge thanks to its author for figuring them out. That project is GPL-3.0; `app/signals.json` is derived from its tables and is GPL-3.0 too, as will be any firmware here that reuses its code or tables.

## Repository layout

| Path | What it is |
|---|---|
| `cad/obd2_enclosure.scad` | Parametric OpenSCAD source for the enclosure (box, lid, shelf, fit test, assembly preview) |
| `cad/components/` | Reference models of the boards and connectors, imported by the SCAD file for the assembly preview (not needed to export the printable parts) |
| `cad/MEASURE_ME.md` | Values still to check with calipers, plus the fastener notes |
| `stl/` | Ready-to-print STLs: `enclosure_box`, `enclosure_lid`, `enclosure_shelf`, `enclosure_fit_test` |
| `wiring/wiring.svg`, `wiring/wiring.png` | Wiring schematic |
| `wiring/svgsch.py` | Python script that draws the schematic (`python wiring/svgsch.py`, needs `cairosvg` for the PNG) |
| `app/dashboard.html` | The customizable phone dashboard the ESP32 will serve (one self-contained file; runs on simulated data away from the dongle) |
| `app/signals.json` | Every signal: id, name, unit, range, and its CAN request and decoding (derived from volvo-ddd, GPL-3.0) |
| `app/FEED.md` | The live data feed format shared by the phone and a future head-unit app |
| `firmware/live_data/` | The dongle's firmware, a ready-to-load build, and how to load it |
| `firmware/tests/` | PC test that checks the firmware's requests and decoding against `signals.json` |
| `firmware/can_capture/` | Listen-only CAN logger for the ESP32, and how to record VIDA's cooling fan test with it |
| `tools/capture.py` | Saves the logger's output to a file on the laptop, with your notes marked in it |
| `app/embed_signals.py` | Copies `signals.json` into `dashboard.html` after you change it |
| `images/` | Enclosure and app previews |

## Hardware

> **Your parts may differ.** The enclosure is sized around the exact boards and connectors used in this build (the models in `cad/components/`). ESP32 dev boards, buck converters, CAN transceiver boards, OBD2 plugs and 5.08 mm headers vary between sellers in size, hole positions and port placement. Check your own parts against the models, adjust the values at the top of `cad/obd2_enclosure.scad`, and print the fit test before the full box.

| Ref | Part | Notes |
|---|---|---|
| J1 | OBD2 (J1962) male plug, right-angle pins | 40 mm (bottom) / 34 mm (top) x 17 mm body. The box wall sits in the groove behind the body |
| J2 | 4-pin 5.08 mm panel-mount pluggable header | 40 x 15 mm flange on the side wall. Wired in parallel with J1 for bench or harness use |
| U1 | 5 V buck converter | 12 V in, 5 V out, 30 V maximum input |
| D1 | SMBJ18A TVS diode (unidirectional, SMB) | Across the buck input, cathode to +12 V, anode to GND. Clamps load-dump and switching spikes (about 29 V at its rated pulse current) so they stay under the buck's 30 V limit |
| U2 | SN65HVD230 CAN transceiver board | 3.3 V. Remove its 120 Ω terminator if fitted: the car's bus is already terminated |
| U3 | ESP32 30-pin dev board, USB-C | USB-C port faces a recessed hole in the end wall |

## Wiring

![Wiring schematic](wiring/wiring.png)

| From | To | Net |
|---|---|---|
| OBD2 pin 16 / J2 pin 1 | Buck IN+ | +12 V (always on) |
| +12 V at buck IN+ | D1 cathode (anode to GND) | TVS clamp across the buck input |
| Buck OUT+ | ESP32 VIN (5 V) | +5 V. Never feed it into 3V3 |
| ESP32 3V3 | SN65HVD230 3V3 | 3.3 V |
| ESP32 GPIO21 (TWAI TX) | SN65HVD230 D / CTX | CAN TX |
| ESP32 GPIO22 (TWAI RX) | SN65HVD230 R / CRX | CAN RX |
| OBD2 pin 6 / J2 pin 3 | SN65HVD230 CANH | CAN-H |
| OBD2 pin 14 / J2 pin 4 | SN65HVD230 CANL | CAN-L |
| OBD2 pins 4 and 5, J2 pin 2, buck GND, D1 anode, transceiver GND, ESP32 GND | one common ground | GND |

- D1 protects the buck from voltage spikes on the car's 12 V line (load dump, starter and alternator transients). Fit it right at the buck's input pins, with the stripe (cathode) to +12 V.
- HS-CAN runs at 500 kbps on OBD2 pins 6 and 14.
- The 2 A fuse for J2 lives in the external J2 harness, not inside the box.
- Use stranded 22–24 AWG wire and heat-shrink every joint.
- Pin 16 is live with the car off, so plan for deep sleep (or wake on CAN activity) in the firmware to avoid draining the battery.

## Two ways to connect: OBD2 plug or hard-wired header

The OBD2 plug (J1) and the 4-pin header (J2) are wired in parallel, so the dongle works either way. Which one to use depends on how long it stays in the car.

**OBD2 plug: for temporary use.** Plug it in for testing, a road trip or a quick diagnostic session, then take it out. The OBD2 port is a service connector, not a place to leave a device for good:
- A dongle hanging off the port can be knocked by the driver's knee or feet and work loose, or damage the port over time.
- Pin 16 is live all the time, even with the car off, so a dongle left plugged in keeps drawing power from the battery.
- It ties up the port, which you need free for scan tools and inspections.

**Hard-wired through the 4-pin header: for full-time use.** Make a small harness from the J2 plug to the car's wiring behind the dash: CAN-H, CAN-L, ground and +12 V.
- The connection is tidy, out of the way, and won't vibrate loose.
- The 2 A inline fuse in the harness protects the car's wiring if anything shorts.
- The OBD2 port stays free.
- You can take +12 V from an **ignition-switched** feed (an add-a-fuse tap on a switched circuit), so the dongle turns off with the car.

Hard-wiring only stops battery drain if the +12 V comes from a switched feed. If you take it from an always-on source, the firmware has to put the ESP32 into deep sleep when the car is off. Also, when the dongle is hard-wired, don't plug it into the OBD2 port at the same time, and remember the plug's pins are live while the harness is connected.



All screws are M2.5 and go into brass heat-set inserts (3.6 mm holes).

| Qty | Part | Used for |
|---|---|---|
| 6 | M2.5 x 12 pan head | 4 through the shelf, its printed legs and the ESP32 into the floor inserts; 2 through the header flange into the inserts behind the side wall |
| 2 | M2.5 x 8 countersunk | Lid, at the plug end (the back edge of the lid hooks into the back wall) |
| 8 | M2.5 heat-set inserts, 3.5 mm OD x 4 mm long | 4 floor bosses, 2 lid posts, 2 header bosses |

## Printing

1. **Print `stl/enclosure_fit_test.stl` first.** It has the plug end, the USB-C wall and the header wall, so you can check the fit in about 20 minutes before printing the whole box.
2. Print the box upright (open side up) and the lid flat.
3. Print the shelf top-down, legs up. The legs are 5 mm OD, so check they clear any parts next to your ESP32's mounting holes.
4. Set the heat-set inserts with a soldering iron before assembly.
5. Header: cut its 4 pins to about 3 mm, solder the wires on with heat-shrink, and lead the wires straight up.

Clearance is 0.25 mm per side (`clr` in the SCAD file). Adjust it if your printer runs tight or loose.

## Still to check with calipers

These are estimates in `cad/obd2_enclosure.scad`. Measure them, update the values at the top of the file, then re-export in OpenSCAD (F6, then F7). Set `part = "box"` (or `lid`, `shelf`, `fit_test`) to export each piece.

| Parameter | Current guess | What it is |
|---|---|---|
| `obd_out_len` | 24.0 | plug length from the groove to the front face |
| `obd_groove` / `obd_groove_d` | 2.0 wide / 1.0 deep | groove behind the plug body (the box wall sits in it) |
| `obd_rim_w` x `obd_rim_h` x `obd_rim_t` | 43 x 20 x 2 | back lip |
| `obd_chamf_h` | 4.0 | height of the angled top corners |
| `esp_holes` | 2.5 mm in from each corner | ESP32 mounting hole centres |
| `hdr_fl_t` | 6.0 | header flange thickness |
| `hdr_body_h` / `hdr_body_d` | 10 / 7 | header body behind the flange: height, and how far it sticks in |
| `hdr_hole_in` | 5.0 | header flange hole centre, measured from each end |

## Safety

This is a prototype for personal use: a third-party device on the car's CAN bus. Plug it in while parked first and verify it before driving.
