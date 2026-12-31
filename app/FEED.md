# Live data feed

One feed, used by every screen: the phone dashboard now, and a head-unit app later. The ESP32 decodes the CAN replies itself and sends plain numbers, so a client never has to know anything about CAN.

## What the dongle serves

The dongle runs a Wi-Fi hotspot and answers on `192.168.4.1`:

| Address | What it returns |
|---|---|
| `http://192.168.4.1/` | `dashboard.html`, the customizable dashboard |
| `http://192.168.4.1/signals.json` | the signal list (`app/signals.json`): ids, names, units, ranges, and the CAN request and decoding for each |
| `ws://192.168.4.1/ws` | the live values, pushed about 10 times a second |
| `http://192.168.4.1/status` | a page that says why there is or isn't data; `/status.json` has the same as JSON |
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

Once a second there is also a `{"status": {"code": "silent", "title": "Nothing is heard from the car"}}` message. The code is `ok` when values are coming in. The codes are in `firmware/live_data/diag.h`.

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

`poll_pause` also answers with `"paused": true` or `false`. Car commands are only accepted from the dongle's own page or from an app that sends no `Origin` header.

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

## Polling plan (for the firmware)

The car only answers one request at a time per module, and each request and reply takes roughly 5 to 20 ms (volvo-ddd's request/response polling). Asking for all ~45 values in a flat round-robin would refresh each one only about once a second, which is too slow for boost and RPM. So the firmware polls by priority, using `priority` and `every_ms` in `signals.json`:

| Priority | Values | How often | Lag to expect |
|---|---|---|---|
| `fast` | boost, RPM, throttle, gear (the 5 shift solenoids), wheel speeds (and so speed) | every 75 to 100 ms each | about 0.1 s |
| `normal` | fuel pressure and pump, timing, VVT, MAF, short-term trim, torque, gear ratio, solenoid currents, Haldex pressure and currents, selector | every 250 to 500 ms | under 0.5 s |
| `slow` | temperatures (coolant, intake air, ATF, Haldex oil), long-term trims, ambient pressure, misfires, fan, A/C | every 1 to 2 s | 1 to 2 s |

How to schedule it:

- Keep a "next due" time for each signal. Each time the bus is free, send the most overdue `fast` signal first, then `normal`, then `slow`.
- Wait for each reply (or a timeout of about 50 ms) before sending the next request to the same module. Different modules (ECM, TCM, DEM) can be in flight at the same time.
- Values that come in the same reply (all four wheel speeds, torque and torque reduction, Haldex pump and solenoid current) cost one request.
- Computed values (boost, gear, speed) are recalculated as soon as any of their inputs arrive.
- Push a WebSocket message about every 100 ms with whatever changed since the last one.

If the fast values still lag in the car, the first thing to try is dropping some `normal` values to `slow`.

## Changing the signal list

1. Edit `app/signals.json`.
2. Run `python app/embed_signals.py`. It copies the list into `dashboard.html`, so the dashboard stays a single file the ESP32 can serve.
3. Update the tables in `firmware/live_data/volvo.h`, run `python firmware/tests/test_volvo.py` (it fails if the two differ), then `python firmware/live_data/make_web_assets.py`, and rebuild the firmware.

## Layouts

The dashboard saves its pages and tiles in the phone browser's local storage (key `xc70-dash-v2`). Settings → Layout copies the layout as JSON, so the same layout can be pasted into another phone or a future head-unit app:

```json
{"v": 2, "u": {"t": "°C", "p": "psi", "s": "km/h"}, "pages": [{"name": "Drive", "w": [{"s": "rpm", "t": "gauge", "z": "l", "hi": 6000}]}]}
```

`s` is the signal id, `t` the style (`gauge`, `bar`, `number`, `graph`, `text`, `lamp`, `list`), `z` the size (`s` small, `m` wide, `l` large), and the optional `min`, `max`, `hi`, `lo` (scale and warning limits) and `l` (label) are in base units.
