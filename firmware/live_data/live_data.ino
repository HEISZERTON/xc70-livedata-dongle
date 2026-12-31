/*
  live_data: the XC70 dongle's firmware.

  Reads live values from the engine, gearbox and Haldex computers over high-speed CAN, and serves the
  dashboard and the live feed (app/FEED.md) on the dongle's own Wi-Fi: http://192.168.4.1/

  What it sends to the car: read requests, and the two reset commands when they're tapped in the
  dashboard while the car stands still. It starts in listen-only mode and sends nothing until it has
  heard clean traffic at the right speed, and it goes quiet again when the bus does, when the bus has
  errors, and when another scan tool is talking.

  Wiring: TWAI TX on GPIO21, RX on GPIO22, SN65HVD230 transceiver, 500 kbps.
  Serial (115200): h for help. Prints the Wi-Fi name and password at start.
  Build: Arduino IDE, "esp32 by Espressif" 3.x, board "ESP32 Dev Module". No other libraries.

  Request bytes and decoding come from vtl/volvo-ddd. GPL-3.0.
*/
#include <Arduino.h>
#include "volvo.h"
#include "can_task.h"
#include "web.h"

void setup() { App::setup(); }
void loop() { App::loop(); }
