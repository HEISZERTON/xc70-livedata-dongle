# Capturing VIDA's cooling fan test

Goal: record exactly what VIDA sends to the engine computer (ECM) when it runs the cooling fan, so the dashboard can get a safe "fan on" button. Nobody has published this command, and guessing it could make the ECM do something else, so we copy what VIDA does.

The dongle runs `can_capture.ino` for this: it only **listens**. In listen-only mode the ESP32 never sends a frame and never acknowledges one, so it can't disturb VIDA or the car.

## What you need

- VIDA with the DiCE, on a laptop
- The dongle, flashed with `can_capture.ino` (below)
- A USB cable from the dongle's ESP32 to the same laptop (or a second one)
- A way onto the bus next to the DiCE: **the 4-pin J2 harness** (best), or an OBD2 Y-splitter cable

## 1. Flash the capture firmware

1. Arduino IDE: install the **esp32** boards package (Boards Manager, "esp32 by Espressif").
2. Open `firmware/can_capture/can_capture.ino`, pick **ESP32 Dev Module**, choose the port, and Upload.
3. Open the Serial Monitor at **921600** baud: you should see `# can_capture: listen-only ...` and a status line every 5 seconds. Close the Serial Monitor again (only one program can use the port).

## 2. Hook it up

- **J2 harness (recommended):** connect only **CAN-H, CAN-L and GND** to the car, and leave the +12 V wire off. The ESP32 runs from the laptop's USB, so there's only one power source.
- **OBD2 Y-splitter:** plug the DiCE into one side and the dongle into the other. The dongle then gets +12 V from the car as well as USB power. Most ESP32 dev boards have a diode that makes this safe, but if you aren't sure about yours, use the J2 harness instead.

## 3. Record

Car parked, handbrake on, **ignition on (position II), engine off** for the first run. Keep hands and cables away from the fan.

1. Start the logger **before VIDA connects to the car**, because VIDA may unlock the ECM while connecting and we need that part too:
   ```
   pip install pyserial
   python tools/capture.py COM5
   ```
   (use your ESP32's port; Device Manager shows it under "Ports")
2. Type `vida connecting` and press Enter, then let VIDA read the car.
3. In VIDA, open the **engine control module (ECM)** and find the cooling fan in its **activation** tests.
4. Type a note and press Enter at **every** step, right as you click in VIDA:
   - `fan start 50%` when you start it (use whatever speed or setting VIDA offers, and write it down)
   - `fan running` once you hear it
   - `fan stop` when you stop it in VIDA
   - if VIDA offers other speeds, do one more run: `fan start 100%` … `fan stop`
   - `exit activation` when you leave the test
5. **Then do it once more with the engine idling** (type `engine running` first). The goal is a fan that can stay on while driving, so we need to know whether the ECM accepts the activation with the engine running, and how long it holds it before giving control back. If VIDA refuses with the engine running, mark `refused` and note VIDA's message.
6. Wait about 10 seconds, then press **Ctrl+C**. The logger prints the file name: `can_capture_<date>_<time>.log`.

If the log shows no frames while VIDA is talking to the car, type `all` (logs every frame on the bus, much bigger) and repeat the fan steps.

## 4. Send it back

Upload the `.log` file in the project thread. From it I can read the exact requests, any unlock step, and how VIDA keeps the activation alive. Then I can build the fan button so it always goes back to ECM control: when you let go, after a time limit, and if the phone disconnects.
