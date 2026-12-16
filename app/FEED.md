# Live data feed

One feed, used by every screen: the phone dashboard now, and a head-unit app later. The ESP32 decodes the CAN replies itself and sends plain numbers, so a client never has to know anything about CAN.

## What the dongle serves

The dongle runs a Wi-Fi hotspot and answers on `192.168.4.1`:

| Address | What it returns |
|---|---|
| `http://192.168.4.1/` | `dashboard.html`, the customizable dashboard |
| `http://192.168.4.1/signals.json` | the signal list (`app/signals.json`): ids, names, units, ranges, and the CAN request and decoding for each |
| `ws://192.168.4.1/ws` | the live values, pushed about 10 times a second |
| `http://192.168.4.1/live.json` | the latest values once, for clients that can't hold a WebSocket open |

## Message format

Each WebSocket message (and the `live.json` reply) is one JSON object:

```json
{"t": 123456, "v": {"rpm": 2450, "boost": 0.44, "atf": 82, "gear": "3", "selector": "D", "s1": false}}
```

- `t` is the dongle's uptime in milliseconds.
- `v` holds the values that were updated since the last message, keyed by the signal `id` in `signals.json`. A message doesn't have to carry every value.
- Numbers are in the base unit listed in `signals.json` (°C, bar, kPa, km/h, %, mA, Nm). Clients convert units themselves (the dashboard lets temperature, pressure and speed each be set separately).
- `kind` in `signals.json` says what the value is: `num` (a number), `text` (a short string such as a gear, `N R 1 2 3 4 5` or the selector `P R N D`) or `bool` (`true`/`false`).
- A value the dongle can't read is simply left out. The dashboard greys out a tile when its value hasn't been updated for 3 seconds.

## Commands (car actions)

The dashboard's wrench button sends a command over the same WebSocket:

```json
{"cmd": "sri_reset"}
```

The dongle does it and answers `{"ack": "sri_reset", "ok": true}`, or `{"ack": "sri_reset", "ok": false, "err": "why"}`. The commands are listed under `actions` in `signals.json`:

| `cmd` | What it does | Frame sent (CAN ID `0x000FFFFE`, extended) |
|---|---|---|
| `sri_reset` | Resets the service reminder (SRI) in the instrument cluster | `CB 51 B2 01 00 00 00 00` |
| `tcm_adapt_reset` | Resets the AW55 gearbox's learned shift adaptation | `CB 6E B2 50 00 00 00 00` |
| `poll_pause` | Pauses or resumes all requests from the dongle (for when another scan tool is plugged in) | none |

Both car commands are sent once, exactly as volvo-ddd sends them. The firmware must refuse them unless the car is stopped (every wheel speed under 1 km/h); the dashboard also asks for a second tap and won't send them while moving.

volvo-ddd's README also lists "reset crash mode", but its code has no such command, so it isn't here. Its other buttons (raising the navigation screen, the rear-seat screens) work through wires to those screens, not CAN.

## Where the values come from

Everything comes from the high-speed CAN bus (500 kbps, OBD2 pins 6 and 14). The request bytes and decoding are those worked out by [vtl/volvo-ddd](https://github.com/vtl/volvo-ddd) for the 2005 XC70 B5254T2 / AW55, which is the same P2 drivetrain as this car. `signals.json` is a derived work of that project and, like it, is GPL-3.0.

- **Requests** go out as extended frames on CAN ID `0x000FFFFE`: byte 0 is `0xC8 + len(req) + 1`, byte 1 is the module's request id, then the request bytes, zero-padded to 8.
- **Replies** come back on each module's own CAN ID (ECM `0x01200021`, TCM `0x01200005`, Haldex DEM `0x01204001`). Long replies are split over several frames and are joined before decoding.
- **Computed values** (`calc` in `signals.json`) are worked out on the dongle: boost = absolute boost pressure minus ambient pressure, current gear from the S1 to S5 shift solenoid pattern, speed as the average of the four wheel speeds.

Not available on this build:

- **Battery voltage, cabin and evaporator temperature, cabin fan speed.** volvo-ddd reads these from the REM and CCM on the low-speed CAN bus, which this dongle doesn't connect to. They stay in `signals.json` marked `unavailable`, in case a second bus is added later.
- **Engine oil temperature and pressure.** volvo-ddd's "oil temperature" and "oil pressure" are the Haldex AWD unit's oil, not the engine's. It doesn't read engine oil values.

A few units are best guesses because volvo-ddd doesn't print them (mass air flow, Haldex oil pressure, turbo control valve duty, idle fuel trim); each is marked with a `note` in `signals.json` and should be checked against a known value in the car.

## Changing the signal list

1. Edit `app/signals.json`.
2. Run `python app/embed_signals.py`. It copies the list into `dashboard.html`, so the dashboard stays a single file the ESP32 can serve.

## Layouts

The dashboard saves its pages and tiles in the phone browser's local storage (key `xc70-dash-v2`). Settings → Layout copies the layout as JSON, so the same layout can be pasted into another phone or a future head-unit app:

```json
{"v": 2, "u": {"t": "°C", "p": "psi", "s": "km/h"}, "pages": [{"name": "Drive", "w": [{"s": "rpm", "t": "gauge", "z": "l", "hi": 6000}]}]}
```

`s` is the signal id, `t` the style (`gauge`, `bar`, `number`, `graph`, `text`, `lamp`, `list`), `z` the size (`s` small, `m` wide, `l` large), and the optional `min`, `max`, `hi`, `lo` (scale and warning limits) and `l` (label) are in base units.
