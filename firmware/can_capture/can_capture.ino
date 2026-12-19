/*
  can_capture: listen-only CAN logger for the XC70 dongle.

  The ESP32 joins the high-speed CAN bus (500 kbps) in LISTEN-ONLY mode: it never sends a
  frame and never acknowledges one, so the car and VIDA can't tell it is there. Every frame it
  hears is printed to USB serial at 921600 baud, one per line, in candump style:

      (12.345) 0FFFFE#CB7AA61248010000

  Lines starting with # are notes (status every 5 s, dropped-frame counts, filter changes).

  Serial commands (send one letter):
    d  diagnostic frames only (default): the tester's request ID 0x000FFFFE and the
       ECM, TCM and Haldex reply IDs
    a  every frame on the bus (busy: the serial link may drop some at full load)

  Wiring is the dongle's: TWAI TX on GPIO21, RX on GPIO22, SN65HVD230 transceiver.
  Use tools/capture.py on the laptop to save the log to a file.
*/
#include "driver/twai.h"

static const gpio_num_t CAN_TX = GPIO_NUM_21;
static const gpio_num_t CAN_RX = GPIO_NUM_22;

// diagnostic IDs (29-bit): tester requests, and replies from ECM, TCM, DEM (Haldex)
static const uint32_t DIAG_IDS[] = {0x000FFFFE, 0x01200021, 0x01200005, 0x01204001};
static bool diagOnly = true;
static uint32_t shown = 0, heard = 0;

struct Filter {
  static bool isDiag(const twai_message_t &m) {
    if (!m.extd) return false;
    for (uint32_t id : DIAG_IDS) if (m.identifier == id) return true;
    return false;
  }
};

void setup() {
  Serial.begin(921600);
  delay(300);
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX, CAN_RX, TWAI_MODE_LISTEN_ONLY);
  g.rx_queue_len = 512;
  twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &t, &f) != ESP_OK || twai_start() != ESP_OK) {
    Serial.println("# ERROR: CAN driver did not start");
    while (true) delay(1000);
  }
  Serial.println("# can_capture: listen-only, 500 kbps, nothing is ever sent");
  Serial.println("# filter: diagnostic frames only (send 'a' for all frames, 'd' for diagnostic only)");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'a' || c == 'd') {
      diagOnly = (c == 'd');
      Serial.println(diagOnly ? "# filter: diagnostic frames only" : "# filter: all frames");
    }
  }

  twai_message_t m;
  if (twai_receive(&m, pdMS_TO_TICKS(20)) == ESP_OK) {
    heard++;
    if (!diagOnly || Filter::isDiag(m)) {
      shown++;
      uint32_t ms = millis();
      char line[64];
      int n = snprintf(line, sizeof line, m.extd ? "(%lu.%03lu) %08lX#" : "(%lu.%03lu) %03lX#",
                       (unsigned long)(ms / 1000), (unsigned long)(ms % 1000), (unsigned long)m.identifier);
      if (m.rtr) n += snprintf(line + n, sizeof line - n, "R");
      else for (int i = 0; i < m.data_length_code && i < 8; i++) n += snprintf(line + n, sizeof line - n, "%02X", m.data[i]);
      Serial.println(line);
    }
  }

  static uint32_t last = 0;
  if (millis() - last >= 5000) {
    last = millis();
    twai_status_info_t s;
    twai_get_status_info(&s);
    Serial.printf("# status: heard %lu, logged %lu, missed %lu, rx errors %lu, bus %s\n",
                  (unsigned long)heard, (unsigned long)shown, (unsigned long)s.rx_missed_count,
                  (unsigned long)s.rx_error_counter, s.state == TWAI_STATE_RUNNING ? "ok" : "not running");
  }
}
