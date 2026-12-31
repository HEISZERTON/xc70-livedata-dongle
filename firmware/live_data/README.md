# live_data: the dongle's firmware

Reads the values in `app/signals.json` over high-speed CAN and serves the dashboard and live feed (`app/FEED.md`) on the dongle's own Wi-Fi.

**Status:** compiled, and the requests, decoding and scheduling are tested on a PC against `signals.json`. **Not yet tested in a car.**

## Load it

Unplug the dongle from the car first. With the ESP32 on USB and `pip install esptool`:

```
python -m esptool --chip esp32 --port COM5 --baud 460800 write-flash 0x0 firmware/live_data/prebuilt/live_data.bin
```

Use your own port. If it can't connect, hold the board's BOOT button while it tries. This also resets the Wi-Fi password.

To update a dongle that already runs this firmware and keep its password, write only the app:

```
python -m esptool --chip esp32 --port COM5 --baud 460800 write-flash 0x10000 firmware/live_data/prebuilt/live_data_update.bin
```

To build it yourself: Arduino IDE, boards package "esp32 by Espressif" 3.x, board **ESP32 Dev Module**, open `live_data.ino`, Upload. No other libraries are needed. The prebuilt file was made with 3.3.13.

## Connect

1. Open a serial monitor at 115200 baud and reset the board. It prints the Wi-Fi name (`XC70-dongle`) and a password it made up on its first start. `p <new password>` changes it.
2. Join that Wi-Fi on the phone. If the phone says there's no internet, choose to stay connected.
3. Open `http://192.168.4.1`.

## No values?

Tap the banner at the top of the dashboard, or open `http://192.168.4.1/status`. It says in plain words what the dongle hears: nothing, unreadable signals, the low-speed bus, clean traffic but no answers, another scan tool, or a CAN board that isn't connected to the ESP32.

To check the ESP32-to-transceiver wires without the car, put the dongle on USB, open the serial monitor and send `t`. It pulses D21 and checks that D22 follows. The result is remembered and shown on the status page and in the log until the next test, so run it again after a repair.

## The log

The dongle keeps a log in its own flash that survives losing power: status changes, counters, the first sight of each ID the car sends, and the first 600 requests and replies after each power-up. It keeps the last 10 power-ups, up to 80 KB each. Download it from the status page (`http://192.168.4.1/log.txt`), or send `l` on the serial console. Times are seconds since that power-up.

## What it sends to the car

- Read requests, at the rates in `signals.json`, and the two reset commands when they're tapped twice in the dashboard. Nothing else.
- It starts listen-only. It only starts asking after half a second of car traffic with no bus errors, so a wrong speed or swapped CAN wires means it stays silent.
- If it finds signals it can't read at 500 kbps, it also listens at 250 and 125 kbps, only to say so on the status page. It never sends at those speeds.
- It stops when the bus goes quiet for 3 seconds, on bus errors, and for 30 seconds after another scan tool's last request. If the modules don't answer, it asks only once every 3 seconds, then every 10.
- The reset commands are refused unless all four wheel speeds were read within the last second and are under 1 km/h.
- With no bus traffic and no phone connected for 10 minutes it goes into deep sleep, and looks for traffic every 5 seconds. On the bench, press the board's EN/RST button to wake it. The transceiver and buck converter still draw some current, so unplug it if the car will stand for days.

## Serial commands (115200 baud)

`s` status, `w` Wi-Fi details, `p <password>` change the password, `t` test the CAN board's wiring, `h` hold D21 low and then high for 20 seconds each so you can follow the signal with a meter and `f` switch it fast for 60 seconds (never in the car: both would block the bus), `l` print the saved log, `r` show every request and reply. For a first test in the car, `r` is the log to save.

## Files

| File | What it is |
|---|---|
| `volvo.h` | Requests, reply joining, decoding, scheduling. Plain C++, tested by `python firmware/tests/test_volvo.py` |
| `can_task.h` | The CAN bus and its safety rules |
| `diag.h` | The plain-words verdicts on the status page |
| `log.h` | The saved log |
| `web.h` | Wi-Fi, web server, serial console, sleep |
| `web_assets.h` | The packed dashboard and signal list. Run `python firmware/live_data/make_web_assets.py` after changing `app/` |

One difference from volvo-ddd: it drops the last byte of replies that span two frames, which affects the rear left wheel speed and the Haldex solenoid current. This firmware keeps it.

GPL-3.0, derived from [vtl/volvo-ddd](https://github.com/vtl/volvo-ddd).
