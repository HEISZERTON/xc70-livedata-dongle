// Everything that touches the CAN bus. Runs in its own task.
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "driver/twai.h"
#include "driver/gpio.h"
#include "soc/gpio_reg.h"
#include "volvo.h"
#include "diag.h"
#include "log.h"

enum Cmd : uint8_t { CMD_SRI, CMD_ADAPT, CMD_PAUSE, CMD_COUNT };
static const char *const CMD_NAME[CMD_COUNT] = {"sri_reset", "tcm_adapt_reset", "poll_pause"};

struct CmdMsg { Cmd cmd; int fd; };
struct AckMsg { Cmd cmd; int fd; bool ok; bool paused; const char *err; };

struct Can {
  static constexpr gpio_num_t TX = GPIO_NUM_21, RX = GPIO_NUM_22;
  static constexpr uint32_t MIN_GAP_MS = 3;          // between two requests
  static constexpr uint32_t QUIET_MS = 3000;         // no traffic for this long: the car is going to sleep
  static constexpr uint32_t OTHER_TESTER_MS = 30000; // stay quiet this long after another scan tool spoke

  enum State : uint8_t { LISTENING, READING, FAULT };

  // shared with the web side, guarded by lock
  inline static SemaphoreHandle_t lock = nullptr;
  inline static Values values;
  inline static QueueHandle_t cmds = nullptr, acks = nullptr;
  // plain words written by this task only
  inline static volatile State state = LISTENING;
  inline static volatile bool paused = false, rawLog = false, otherTester = false;
  inline static volatile uint32_t lastTraffic = 0, heard = 0, replies = 0, timeouts = 0, refused = 0, busErrors = 0;
  inline static volatile uint32_t kbps = 500, lastFrame = 0, lastError = 0, lastReplyAt = 0, lastHigh = 0, framesPerSec = 0;
  inline static volatile bool testWanted = false, holdWanted = false, fastWanted = false;
  inline static volatile uint32_t heardAt[3] = {}, errorsAt[3] = {};  // at 500, 250 and 125 kbps
  static int speedIndex() { return kbps == 500 ? 0 : kbps == 250 ? 1 : 2; }
  static const char *perSpeed(const volatile uint32_t *c, char *s, size_t cap) {
    snprintf(s, cap, "500 kbps: %lu, 250: %lu, 125: %lu", (unsigned long)c[0], (unsigned long)c[1], (unsigned long)c[2]);
    return s;
  }
  enum TestResult : uint8_t { TEST_NONE, TEST_PASS, TEST_FAIL };
  inline static volatile uint8_t lastTest = TEST_NONE;  // kept in flash until the next test

  static void loadTest() {
    Preferences p;
    p.begin("dongle", false);
    lastTest = p.getUChar("test", TEST_NONE);
    p.end();
  }
  static void saveTest(TestResult r) {
    if (lastTest == r) return;
    lastTest = r;
    Preferences p;
    p.begin("dongle", false);
    p.putUChar("test", r);
    p.end();
  }
  static const char *testText() { return lastTest == TEST_PASS ? "passed" : lastTest == TEST_FAIL ? "FAILED" : "not run yet"; }

  inline static Scheduler sched;
  inline static Reassembler rx[MOD_COUNT];
  inline static int rxReq[MOD_COUNT] = {-1, -1, -1};
  inline static bool installed = false;
  inline static uint32_t seenErrors = 0, speedSince = 0, cleanSince = 0, cleanFrames = 0, errBase = 0;
  inline static uint32_t lastSend = 0, lastReply = 0, activeSince = 0, otherTesterAt = 0, faultAt = 0;
  inline static int lastSent = -1, strikes = 0;

  static bool begin(twai_mode_t mode, uint32_t speed = 500) {
    if (installed) { twai_stop(); twai_driver_uninstall(); installed = false; }
    twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(TX, RX, mode);
    g.rx_queue_len = 256;
    g.tx_queue_len = 2;
    g.alerts_enabled = TWAI_ALERT_TX_SUCCESS | TWAI_ALERT_TX_FAILED;
    twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
    if (speed == 250) t = TWAI_TIMING_CONFIG_250KBITS();
    if (speed == 125) t = TWAI_TIMING_CONFIG_125KBITS();
    twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    if (twai_driver_install(&g, &t, &f) != ESP_OK) return false;
    installed = true;
    kbps = speed;
    seenErrors = 0;
    // The transceiver drives this pin firmly, so a pull-down only shows when it isn't there.
    gpio_set_pull_mode(RX, GPIO_PULLDOWN_ONLY);
    return twai_start() == ESP_OK;
  }

  static void listen(uint32_t now, uint32_t speed = 500) {
    speedSince = now;
    if (!begin(TWAI_MODE_LISTEN_ONLY, speed)) { state = FAULT; faultAt = now; return; }
    state = LISTENING;
    cleanFrames = 0; cleanSince = now; errBase = 0;
  }

  static void startReading(uint32_t now) {
    if (!begin(TWAI_MODE_NORMAL)) { state = FAULT; faultAt = now; return; }
    state = READING;
    activeSince = lastReply = now;
    lastTraffic = now;
    sched.reset(now);
    for (int m = 0; m < MOD_COUNT; m++) { rx[m].active = false; rxReq[m] = -1; }
  }

  static bool transmit(const uint8_t *data) {
    twai_message_t m = {};
    m.identifier = TESTER_ID;
    m.extd = 1;
    m.ss = 1;  // single shot: never hammer the bus with automatic repeats
    m.data_length_code = 8;
    memcpy(m.data, data, 8);
    logFrame('>', m);
    return twai_transmit(&m, 0) == ESP_OK;
  }

  static constexpr uint32_t FIRST_FRAMES = 40;  // this many go into the saved log whole, with their speed
  // After that, the saved log gets the first requests and replies, and the first sight of each ID the car sends.
  static void noteId(const twai_message_t &m) {
    static uint32_t seen[48];
    static int n = 0;
    uint32_t id = m.identifier | (m.extd ? 0x80000000u : 0);
    for (int i = 0; i < n; i++) if (seen[i] == id) return;
    if (n == 48) return;
    seen[n++] = id;
    if (heard <= FIRST_FRAMES) return;  // already in the log
    char s[48];
    frameText('*', m, s, sizeof s);
    Log::line("%lu kbps %s", (unsigned long)kbps, s);
  }
  static int frameText(char dir, const twai_message_t &m, char *s, size_t cap) {
    int n = snprintf(s, cap, "%c %08lX#", dir, (unsigned long)m.identifier);
    for (int i = 0; i < m.data_length_code && i < 8; i++) n += snprintf(s + n, cap - n, "%02X", m.data[i]);
    return n;
  }
  static void logFrame(char dir, const twai_message_t &m) {
    static int saved = 0;
    if (saved < 600) {
      saved++;
      char f[48];
      frameText(dir, m, f, sizeof f);
      Log::line("%s", f);
    }
    if (!rawLog) return;
    char s[48];
    int n = snprintf(s, sizeof s, "%lu ", (unsigned long)millis());
    n += frameText(dir, m, s + n, sizeof s - n);
    if (Serial.availableForWrite() > n + 2) Serial.println(s);  // drop log lines rather than stall the bus
  }

  static void onFrame(const twai_message_t &m, uint32_t now) {
    heard = heard + 1;
    heardAt[speedIndex()] = heardAt[speedIndex()] + 1;
    lastFrame = now;
    if (heard <= FIRST_FRAMES) {
      char s[48];
      frameText('*', m, s, sizeof s);
      Log::line("%lu kbps %s", (unsigned long)kbps, s);
    }
    if (m.extd && m.identifier == TESTER_ID) {  // our own frames don't come back, so this is another tool
      if (!otherTester) Log::say("another scan tool is on the bus: not sending for 30 s after it stops");
      otherTester = true; otherTesterAt = now;
      logFrame('<', m);
      return;
    }
    int mod = m.extd ? Volvo::modByReplyId(m.identifier) : -1;
    if (mod < 0) { lastTraffic = now; noteId(m); return; }  // only the car's own traffic counts as "awake"
    logFrame('<', m);
    if (m.rtr || m.data_length_code != 8) return;

    const uint8_t *d = m.data;
    if (d[0] & 0x80) {
      rxReq[mod] = -1;
      int asked = sched.inFlight[mod];
      if (d[2] == 0x7F && asked >= 0) { refused = refused + 1; sched.missed(asked, now); rx[mod].active = false; return; }
      rxReq[mod] = Volvo::matchReply(mod, d);
    }
    if (rx[mod].feed(d, 8) && rxReq[mod] >= 0) {
      int r = rxReq[mod];
      rxReq[mod] = -1;
      if (rx[mod].len < REQ[r].need) return;  // cut short: better no value than a wrong one
      replies = replies + 1;
      lastReply = now;
      lastReplyAt = now;
      sched.answered(r);
      xSemaphoreTake(lock, portMAX_DELAY);
      Volvo::decode(r, rx[mod].buf, values, now);
      xSemaphoreGive(lock);
    }
  }

  static void drain() {
    twai_message_t m;
    while (twai_receive(&m, 0) == ESP_OK) onFrame(m, millis());
  }

  // Sends a car command once and waits until the bus took it.
  static const char *sendCommand(Cmd c) {
    if (state != READING) return "The car isn't awake. Turn the ignition on.";
    if (paused) return "Reading is paused, so the dongle can't tell that the car is stopped. Resume first.";
    if (otherTester) return "Another scan tool is using the bus.";
    static const uint8_t FRAME[2][8] = {{0xCB, 0x51, 0xB2, 0x01}, {0xCB, 0x6E, 0xB2, 0x50}};
    uint32_t a;
    for (int i = 0; i < 20; i++) {  // let a read request that's still going out finish first
      twai_status_info_t s;
      if (twai_get_status_info(&s) == ESP_OK && s.msgs_to_tx == 0) break;
      delay(1);
    }
    twai_read_alerts(&a, 0);
    for (int attempt = 0; attempt < 3; attempt++) {  // a repeat only follows a frame that did not get out
      drain();
      if (!Volvo::stopped(values, millis())) return "Only works at a standstill, with the ignition on.";
      if (!transmit(FRAME[c])) return "The CAN bus is busy. Try again.";
      if (twai_read_alerts(&a, pdMS_TO_TICKS(100)) != ESP_OK) return "No confirmation from the CAN bus.";
      if (a & TWAI_ALERT_TX_SUCCESS) return nullptr;
    }
    return "The CAN bus didn't take the command. Try again.";
  }

  static void handleCommands() {
    CmdMsg c;
    if (xQueueReceive(cmds, &c, 0) != pdTRUE) return;
    AckMsg a = {c.cmd, c.fd, true, false, nullptr};
    if (c.cmd == CMD_PAUSE) {
      paused = !paused;
    } else {
      a.err = sendCommand(c.cmd);
      a.ok = !a.err;
      lastSent = -1;
      Log::say("command %s: %s", CMD_NAME[c.cmd], a.ok ? "sent" : a.err);
    }
    a.paused = paused;
    xQueueSend(acks, &a, 0);
  }

  static void checkHealth(uint32_t now) {
    static uint32_t at = 0;
    if (now - at < 250) return;
    at = now;
    twai_status_info_t s;
    if (!installed || twai_get_status_info(&s) != ESP_OK) return;
    if (s.bus_error_count != seenErrors) { busErrors = busErrors + (s.bus_error_count - seenErrors); errorsAt[speedIndex()] = errorsAt[speedIndex()] + (s.bus_error_count - seenErrors); seenErrors = s.bus_error_count; lastError = now; }

    if (state == LISTENING) {
      // half a second of steady traffic without one bus error means right speed and good wiring
      if (s.bus_error_count != errBase) { errBase = s.bus_error_count; cleanFrames = heard; cleanSince = now; }
      if (!cleanFrames) { cleanFrames = heard; cleanSince = now; }
      if (now - cleanSince >= 500) {
        if (heard - cleanFrames >= 20 && now - lastTraffic < 500 && !otherTester && kbps == 500) startReading(now);
        else { cleanFrames = heard; cleanSince = now; }
      }
      // Something is there but unreadable: listen at the other speeds Volvo uses, only to say so on the
      // status page. The dongle never sends at them. 500 is by far the likeliest, so it gets most of the
      // time, and all of it once two messages came in at 500: then the speed is right and the wiring isn't.
      if (state == LISTENING && now - speedSince > (kbps == 500 ? 10000u : 3000u) && now - lastFrame > 3000) {
        if (kbps != 500) listen(now, kbps == 250 ? 125 : 500);
        else if (heardAt[0] < 2 && lastError && now - lastError < 1000 && since(lastHigh, now) < 1000) listen(now, 250);
      }
    } else if (state == READING) {
      if (s.state != TWAI_STATE_RUNNING || s.tx_error_counter >= 96 || s.rx_error_counter >= 96) {
        strikes++;
        Log::say("bus errors (tx %lu, rx %lu): stopped sending", (unsigned long)s.tx_error_counter, (unsigned long)s.rx_error_counter);
        state = FAULT; faultAt = now;
        twai_stop(); twai_driver_uninstall(); installed = false;
      } else if (now - lastTraffic > QUIET_MS) {
        listen(now);
      } else if (now - activeSince > 60000) {
        strikes = 0;
      }
    }
  }

  // Something unreadable is on the wires: measure its pulses for a few milliseconds, for the log.
  // Only watches D22. A few times per power-up, so the log doesn't fill.
  static void measurePulses(uint32_t now) {
    static uint32_t at = 0;
    static int done = 0;
    if (state != LISTENING || done >= 12 || !lastError || since(lastError, now) > 300 || (done && now - at < 8000)) return;
    static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    static uint32_t len[600];
    const uint32_t mhz = getCpuFrequencyMhz(), limit = 6000 * mhz, bit = 1u << RX;
    int n = 0;
    portENTER_CRITICAL(&mux);  // an interrupt in the middle would look like a long pulse
    uint32_t start = ESP.getCycleCount(), edge = start, was = REG_READ(GPIO_IN_REG) & bit, first = was;
    while (n < 600) {
      uint32_t v = REG_READ(GPIO_IN_REG) & bit, t = ESP.getCycleCount();
      if (v != was) { len[n++] = t - edge; edge = t; was = v; }
      if (t - start > limit) break;
    }
    portEXIT_CRITICAL(&mux);
    if (n < 20) return;
    at = now; done++;
    Pulses p;
    for (int i = 1; i < n; i++) p.add(((i & 1) != 0) == (first != 0), len[i] * 1000ull / mhz);  // the first one was cut off
    char s[260];
    Pulses::text(p.low, s, sizeof s);
    Log::line("D22 low for us:count %s", s);
    Pulses::text(p.high, s, sizeof s);
    Log::line("D22 high for us:count %s", s);
  }

  static void poll(uint32_t now) {
    uint32_t a = 0;
    if (twai_read_alerts(&a, 0) == ESP_OK && (a & TWAI_ALERT_TX_FAILED) && !(a & TWAI_ALERT_TX_SUCCESS) && lastSent >= 0) {
      sched.notSent(lastSent, now);
      lastSent = -1;
    }
    for (int m = 0; m < MOD_COUNT; m++)
      if (sched.inFlight[m] >= 0 && now - sched.sentAt[m] > REPLY_TIMEOUT_MS) timeouts = timeouts + 1;
    sched.expire(now);
    // Nobody answers (ignition off, but the bus is still awake): only knock now and then, so the
    // dongle doesn't keep the car from going to sleep.
    uint32_t silent = now - lastReply, gap = silent > 60000 ? 10000 : silent > 5000 ? 3000 : MIN_GAP_MS;
    if (now - lastSend < gap) return;
    int r = silent > 5000 ? knock() : sched.next(now);
    if (r < 0) return;
    uint8_t d[8];
    Volvo::buildRequest(r, d);
    lastSend = now;
    if (transmit(d)) { sched.sent(r, now); lastSent = r; }
  }

  static int knock() {  // one request per module in turn
    static int i = 0;
    static const uint8_t R[] = {R_rpm, R_selector, R_wheel_fl};
    int r = R[i++ % 3];
    return sched.inFlight[REQ[r].mod] < 0 ? r : -1;
  }

  static void countRate(uint32_t now) {
    static uint32_t at = 0, last = 0;
    if (now - at < 1000) return;
    uint32_t n = replies;
    xSemaphoreTake(lock, portMAX_DELAY);
    values.set(V_can_rate, (n - last) * 1000.0f / (now - at), now);
    xSemaphoreGive(lock);
    at = now; last = n;
    static uint32_t frames = 0;
    framesPerSec = heard - frames;
    frames = heard;
  }

  static void task(void *) {
    listen(millis());
    for (;;) {
      twai_message_t m;
      if (installed) {
        if (twai_receive(&m, 1) == ESP_OK) { onFrame(m, millis()); drain(); }
      } else {
        delay(20);
      }
      uint32_t now = millis();
      if (otherTester && now - otherTesterAt > OTHER_TESTER_MS) otherTester = false;
      if (gpio_get_level(RX)) lastHigh = now;
      checkHealth(now);
      measurePulses(now);
      if (testWanted) { testWanted = false; wiringTest(now); }
      if (holdWanted) { holdWanted = false; holdTest(millis(), false); }
      if (fastWanted) { fastWanted = false; holdTest(millis(), true); }
      handleCommands();
      now = millis();
      if (state == READING && !paused && !otherTester) poll(now);
      if (state == FAULT && now - faultAt > 5000UL * min(strikes + 1, 12)) listen(now);
      countRate(now);
    }
  }

  static void start() {
    lock = xSemaphoreCreateMutex();
    cmds = xQueueCreate(4, sizeof(CmdMsg));
    acks = xQueueCreate(4, sizeof(AckMsg));
    lastTraffic = millis();
    xTaskCreatePinnedToCore(task, "can", 6144, nullptr, 10, nullptr, 1);
  }

  // Milliseconds since t. Never negative: another task may have moved t on after now was read.
  static uint32_t since(uint32_t t, uint32_t now) { return max((int32_t)(now - t), (int32_t)0); }

  static Facts facts() {
    uint32_t now = millis();
    Facts f = {};
    f.fault = state == FAULT; f.reading = state == READING; f.paused = paused; f.otherTester = otherTester;
    f.rxAlive = state == FAULT || (lastHigh && since(lastHigh, now) < 1000);
    f.kbps = kbps;
    f.framesNow = lastFrame && since(lastFrame, now) < 2000;
    f.errorsNow = lastError && since(lastError, now) < 5000;
    f.repliesNow = lastReplyAt && since(lastReplyAt, now) < 2000;
    f.testFailed = lastTest == TEST_FAIL;
    return f;
  }

  // Bench check of the ESP32-to-transceiver wires: what goes in at CTX must come back on CRX. It puts
  // a few very short pulses on the CAN wires, so it only runs from the USB console and never when the
  // dongle has heard a car since it started.
  static void wiringTest(uint32_t now) {
    if (lastFrame || lastError) { Log::say("test: skipped, there is something on the CAN wires. Unplug the dongle from the car and reset it first."); return; }
    if (installed) { twai_stop(); twai_driver_uninstall(); installed = false; }
    gpio_reset_pin(TX); gpio_reset_pin(RX);
    gpio_set_direction(RX, GPIO_MODE_INPUT);
    gpio_set_pull_mode(RX, GPIO_PULLDOWN_ONLY);
    gpio_set_level(TX, 1);
    gpio_set_direction(TX, GPIO_MODE_INPUT_OUTPUT);  // also read back, so we know that D21 really moves
    delay(2);
    int idleHigh = 0, followed = 0, driven = 0;
    for (int i = 0; i < 20; i++) {
      gpio_set_level(TX, 1); delayMicroseconds(200);
      bool hi = gpio_get_level(RX), up = gpio_get_level(TX);
      gpio_set_level(TX, 0); delayMicroseconds(50);
      bool lo = !gpio_get_level(RX);
      driven += up && !gpio_get_level(TX);
      gpio_set_level(TX, 1);
      idleHigh += hi; followed += hi && lo;
    }
    Log::say("test: D21 switched %d/20, D22 idle high %d/20, D22 followed %d/20", driven, idleHigh, followed);
    // Narrow down a failure. D21: does a CAN board input hang on it? That input has its own weak
    // pull-up, so after a short low the line climbs back within a few microseconds; a loose wire doesn't.
    // The ESP32's own pull-up must be off before the pin is let go, or it charges the line itself.
    gpio_set_pull_mode(TX, GPIO_FLOATING);
    uint32_t rise = 0;  // the slowest of 5
    for (int i = 0; i < 5; i++) {
      gpio_set_level(TX, 0);
      gpio_set_direction(TX, GPIO_MODE_INPUT_OUTPUT);
      delayMicroseconds(50);
      gpio_set_direction(TX, GPIO_MODE_INPUT);
      uint32_t t = micros();
      while (!gpio_get_level(TX) && micros() - t < 2000) {}
      rise = max(rise, (uint32_t)(micros() - t));
    }
    // Can we pull each line low at all? If not, it is stuck to 3V3. Weakest drive, 20 us at a time.
    // And if D21 follows D22, the two wires are swapped.
    auto pulse = [](gpio_num_t out, gpio_num_t in, bool &wentLow) {
      int n = 0;
      wentLow = true;
      gpio_set_drive_capability(out, GPIO_DRIVE_CAP_0);
      for (int i = 0; i < 20; i++) {
        gpio_set_level(out, 0);
        gpio_set_direction(out, GPIO_MODE_INPUT_OUTPUT);
        delayMicroseconds(20);
        wentLow &= !gpio_get_level(out);
        bool lo = !gpio_get_level(in);
        gpio_set_direction(out, GPIO_MODE_INPUT);
        delayMicroseconds(200);
        n += lo && gpio_get_level(in);
      }
      gpio_set_drive_capability(out, GPIO_DRIVE_CAP_DEFAULT);
      return n;
    };
    gpio_set_pull_mode(TX, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(RX, GPIO_PULLUP_ONLY);
    bool low21, low22;
    int forward = pulse(TX, RX, low21), swapped = pulse(RX, TX, low22);
    gpio_set_pull_mode(RX, GPIO_PULLDOWN_ONLY);
    // Is CTX on another pin by mistake? Pull each free pin low for a moment and watch D22.
    int other = -1;
    if (followed < 20) {
      for (int p : {4, 5, 13, 14, 15, 16, 17, 18, 19, 23, 25, 26, 27, 32, 33}) {
        gpio_num_t g = (gpio_num_t)p;
        gpio_reset_pin(g);
        bool ok;
        if (pulse(g, RX, ok) == 20) other = p;
        gpio_reset_pin(g);
      }
    }
    // Hold D21 low: a CAN board without 3V3 lives off D21 for a moment, then D22 drops.
    int highMs = 0;
    if (low21) {
      gpio_set_level(TX, 0);
      gpio_set_direction(TX, GPIO_MODE_OUTPUT);
      while (highMs < 50 && gpio_get_level(RX)) { delay(1); highMs++; }
      gpio_set_level(TX, 1);
    }
    Log::say("test: D21 climbs back in %lu us, D22 follows D21 %d/20, D21 follows D22 %d/20, D21 can go low: %s, D22 can go low: %s, D22 stays high for %d ms",
             (unsigned long)rise, forward, swapped, low21 ? "yes" : "no", low22 ? "yes" : "no", highMs);
    if (other >= 0) Log::say("test: D22 follows pin D%d", other);
    if (followed && swapped == 20) Log::say("test: FAIL, D21 and D22 touch each other.");
    else if (followed == 20) Log::say("test: PASS, the ESP32 and the CAN board are wired correctly. This does not check the wires to the OBD2 plug.");
    else if (swapped == 20) Log::say("test: FAIL, the two signal wires are swapped: CTX must go to D21 and CRX to D22.");
    else if (other >= 0) Log::say("test: FAIL, CTX is wired to D%d instead of D21.", other);
    else if (!low21) Log::say("test: FAIL, D21 is held high. Its wire touches 3V3 or another output.");
    else if (!idleHigh) Log::say("test: FAIL, nothing on D22. Check the CAN board's 3V3 and GND, and CRX/RXD to D22.");
    else if (followed) Log::say("test: FAIL, it works only some of the time. Look for a loose wire or a bad solder joint.");
    else if (rise > 100) Log::say("test: FAIL, D21 is not connected to the CAN board. Check the wire from D21 to CTX/TXD and both its joints.");
    else if (highMs < 50) Log::say("test: FAIL, the CAN board seems to have no 3V3 or GND of its own.");
    else Log::say("test: FAIL, something hangs on D21, but the CAN board doesn't react to it. Check D21 to CTX with a meter, then test again with CAN-H and CAN-L disconnected from the plug.");
    saveTest(followed == 20 && swapped < 20 ? TEST_PASS : TEST_FAIL);
    gpio_reset_pin(TX);
    listen(now);
  }

  // Holds D21 low, then high, long enough to follow the signal with a meter. A low D21 blocks a CAN bus,
  // so this must never run in the car: USB console only, not when anything was heard since the start,
  // and it first watches D22 for 2 seconds.
  // fast: 100 us low, 100 us high for a minute instead. Many 5 V CAN chips let go of the bus when D21 stays
  // low for longer than about 0.3 ms, so a slow signal shows nothing there. A meter shows the average.
  static void holdTest(uint32_t now, bool fast) {
    if (installed) { twai_stop(); twai_driver_uninstall(); installed = false; }
    gpio_reset_pin(TX); gpio_reset_pin(RX);
    gpio_set_direction(RX, GPIO_MODE_INPUT);
    gpio_set_pull_mode(RX, GPIO_PULLDOWN_ONLY);
    gpio_set_level(TX, 1);
    gpio_set_direction(TX, GPIO_MODE_INPUT_OUTPUT);
    delay(5);
    bool quiet = !lastFrame && !lastError;
    int was = gpio_get_level(RX);
    for (uint32_t t = micros(); quiet && micros() - t < 2000000;) {
      quiet = gpio_get_level(RX) == was;
      if ((micros() - t) % 100000 < 20) delay(1);
    }
    if (!quiet) Log::say("hold: not started, there is something on the CAN wires. Unplug the dongle from the car and reset it first.");
    else {
      if (fast) {
        Log::say("hold: D21 is switching FAST for 60 seconds, measure now");
        for (uint32_t t = millis(); millis() - t < 60000; delay(1))
          for (uint32_t u = micros(); micros() - u < 50000;) {
            gpio_set_level(TX, 0); delayMicroseconds(100);
            gpio_set_level(TX, 1); delayMicroseconds(100);
          }
      }
      for (int level = 0; !fast && level < 2; level++) {
        gpio_set_level(TX, level);
        Log::say("hold: D21 is %s for 20 seconds, measure now", level ? "HIGH" : "LOW");
        delay(20000);
        Log::say("hold: D21 reads %s, D22 reads %s", gpio_get_level(TX) ? "high" : "low", gpio_get_level(RX) ? "high" : "low");
      }
      Log::say("hold: done");
    }
    gpio_reset_pin(TX);
    listen(now = millis());
  }

  static const char *describe() {
    if (state == FAULT) return "bus errors, waiting before trying again";
    if (state == LISTENING) return since(lastTraffic, millis()) < 1000 ? "listening, checking the bus" : "listening, the car's bus is quiet";
    if (paused) return "paused";
    if (otherTester) return "waiting for another scan tool";
    return since(lastReply, millis()) < 1000 ? "reading" : "asking, no answer (ignition off?)";
  }
};
