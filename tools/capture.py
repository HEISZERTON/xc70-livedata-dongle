#!/usr/bin/env python3
"""Save the dongle's CAN capture to a file, with your own notes in between.

    pip install pyserial
    python tools/capture.py COM5                 (Windows; check Device Manager for the port)
    python tools/capture.py /dev/ttyUSB0         (Linux / macOS)

While it runs, type a note and press Enter (for example "fan 100% start"): it goes into the log
as a line starting with "# MARK", at the exact moment you pressed Enter. Type "all" or "diag" to
switch the dongle between every frame and diagnostic frames only. Ctrl+C stops and saves.
"""
import sys, time, threading, datetime, pathlib

try:
    import serial
except ImportError:
    sys.exit("pyserial is missing: run  pip install pyserial")

if len(sys.argv) < 2:
    sys.exit(__doc__)
port = sys.argv[1]
out = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else
                   f"can_capture_{datetime.datetime.now():%Y%m%d_%H%M%S}.log")

ser = serial.Serial(port, 921600, timeout=0.2)
log = out.open("w", encoding="utf-8", buffering=1)
lock = threading.Lock()
t0 = time.time()
frames = 0

def write(line):
    with lock:
        log.write(line + "\n")

def notes():
    for text in sys.stdin:
        text = text.strip()
        if text in ("all", "diag"):
            ser.write(b"a" if text == "all" else b"d")
            continue
        if text:
            write(f"# MARK {time.time() - t0:9.3f}s  {text}")
            print(f"   marked: {text}")

threading.Thread(target=notes, daemon=True).start()
print(f"Logging {port} to {out}. Type a note and press Enter to mark a moment. Ctrl+C to stop.")
write(f"# capture started {datetime.datetime.now().isoformat(timespec='seconds')} on {port}")
try:
    while True:
        raw = ser.readline()
        if not raw:
            continue
        line = raw.decode("ascii", "replace").rstrip()
        write(line)
        if line.startswith("#"):
            print(line)
        else:
            frames += 1
            if frames % 200 == 0:
                print(f"   {frames} frames logged")
except KeyboardInterrupt:
    pass
finally:
    write("# capture stopped")
    log.close()
    print(f"Saved {frames} frames to {out.resolve()}")
