// Turns what the dongle measures into a plain answer to "why is there no data?".
// No Arduino code in here: tested on a PC by firmware/tests.
#pragma once
#include <stdint.h>

struct Facts {
  bool fault, reading, paused, otherTester;
  bool rxAlive;           // D22 is high between signals. A must, but no proof that the CAN board works
  uint32_t kbps;          // speed being listened at
  bool framesNow;         // clean frames in the last 2 s
  bool errorsNow;         // unreadable signals in the last 5 s
  bool repliesNow;        // answers in the last 2 s
  bool testFailed;        // the last self-test on USB failed (remembered across power loss)
};
struct Verdict { const char *code, *title, *help; };

struct Diag {
  static Verdict judge(const Facts &f) {
    if (!f.rxAlive && !f.framesNow)
      return {"no_transceiver", "The CAN board isn't answering the ESP32",
              "Check its 3V3 and GND wires, and that its CRX (or RXD) pin goes to D22 on the ESP32, not to the pin marked RX."};
    if (f.otherTester)
      return {"other_tester", "Another scan tool is on the bus", "The dongle stays quiet until 30 seconds after that tool stops."};
    if (f.paused) return {"paused", "Reading is paused", "Resume it with the wrench button in the dashboard."};
    if (f.reading && f.repliesNow) return {"ok", "Working: the car is answering", ""};
    if (f.fault)
      return {"fault", "The bus had errors while the dongle was asking, so it stopped",
              "It tries again by itself. If this keeps coming back, check that CAN-H and CAN-L are firmly connected and that the CAN board has no 120 ohm resistor fitted."};
    if (f.reading)
      return {"no_reply", "The dongle hears the car, but the engine, gearbox and AWD computers don't answer",
              "Turn the ignition fully on (position II) or start the engine. If it is on, note the numbers below."};
    if (f.framesNow && f.kbps == 500) return {"checking", "The dongle hears the car and is checking the signal", "This takes a second."};
    if (f.framesNow && f.kbps == 125)
      return {"low_speed_bus", "This is the car's low-speed bus", "The wires are on OBD2 pins 3 and 11. Move them to pin 6 (CAN-H) and pin 14 (CAN-L)."};
    if (f.framesNow)
      return {"wrong_speed", "The car's bus runs at another speed than expected", "The dongle hears clean traffic at 250 kbps instead of 500. It won't send anything."};
    if (f.errorsNow)
      return {"garbled", "There is a signal on the CAN wires, but it can't be read",
              "One of the two CAN wires is probably loose or on the wrong pin, or the ground is missing. CAN-H goes to OBD2 pin 6, CAN-L to pin 14, GND to pins 4 and 5."};
    if (f.testFailed)
      return {"failed_test", "Nothing is heard, and the CAN board failed its last self-test",
              "The fault is in the dongle, not the car. Check the CAN board's GND and 3V3 joints and that CAN-H and CAN-L don't touch, then run the self-test again over USB."};
    return {"silent", "Nothing is heard from the car",
            "Turn the ignition on. If it is on, CAN-H and CAN-L are swapped, not connected, or on the wrong pins: CAN-H goes to OBD2 pin 6, CAN-L to pin 14. Seen from the wire side, the plug's pin numbers are mirrored."};
  }
};
