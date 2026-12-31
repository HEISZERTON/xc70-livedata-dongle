// Turns what the dongle measures into a plain answer to "why is there no data?".
// No Arduino code in here: tested on a PC by firmware/tests.
#pragma once
#include <stdint.h>
#include <stdio.h>

struct Facts {
  bool fault, reading, paused, otherTester;
  bool rxAlive;           // D22 is high between signals. A must, but no proof that the CAN board works
  uint32_t kbps;          // speed being listened at
  bool framesNow;         // clean frames in the last 2 s
  bool errorsNow;         // unreadable signals in the last 5 s
  bool repliesNow;        // answers in the last 2 s
  bool testFailed;        // the last self-test on USB failed (remembered across power loss)
};
// How long the signal on D22 stays low and high. On a healthy 500 kbps bus every length is close to a
// multiple of 2 us. Other lengths show what is wrong: all low ones too short or too long means a bad ground
// or one CAN wire missing, a scatter means noise, multiples of 8 us mean the 125 kbps bus.
struct Pulses {
  static constexpr int N = 25;  // steps of half a microsecond, the last one is "12 us and longer"
  uint16_t low[N] = {}, high[N] = {};
  int total = 0;
  void add(bool isLow, uint32_t ns) {
    uint32_t i = (ns + 250) / 500;
    (isLow ? low : high)[i < N ? i : N - 1]++;
    total++;
  }
  static int text(const uint16_t *h, char *s, size_t cap) {  // "2.0:31 4.0:12 12+:9"
    int n = 0;
    s[0] = 0;
    for (int i = 0; i < N && n < (int)cap - 14; i++) {
      if (!h[i]) continue;
      if (i == N - 1) n += snprintf(s + n, cap - n, "%s12+:%u", n ? " " : "", h[i]);
      else n += snprintf(s + n, cap - n, "%s%d.%d:%u", n ? " " : "", i / 2, i % 2 * 5, h[i]);
    }
    return n;
  }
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
              "The fault is in the dongle, not the car. Check the D21 to CTX wire, the CAN board's GND and 3V3 joints and that CAN-H and CAN-L don't touch, then run the self-test again over USB."};
    return {"silent", "Nothing is heard from the car",
            "Turn the ignition on. If it is on, CAN-H and CAN-L are swapped, not connected, or on the wrong pins: CAN-H goes to OBD2 pin 6, CAN-L to pin 14. Seen from the wire side, the plug's pin numbers are mirrored."};
  }
};
