// Wi-Fi hotspot, dashboard, live feed, serial console and sleep.
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include "driver/gpio.h"
#include "esp_http_server.h"
#include "esp_random.h"
#include "esp_sleep.h"
#include "can_task.h"
#include "log.h"
#include "web_assets.h"

struct App {
  static constexpr const char *BUILD = "10";
  static constexpr const char *SSID = "XC70-dongle";
  static constexpr uint32_t SLEEP_AFTER_MS = 10 * 60 * 1000;  // bus quiet and no phone connected
  static constexpr uint32_t SLEEP_CHECK_S = 5;                // then look for traffic this often
  static constexpr size_t MSG_MAX = 2560;

  inline static httpd_handle_t server = nullptr;
  inline static char pass[64] = "";
  inline static char msg[MSG_MAX];
  inline static volatile bool pushing = false;
  inline static uint32_t lastPhone = 0;
  inline static char trusted, untrusted;  // only their addresses are used, to tag a WebSocket

  static esp_err_t sendGz(httpd_req_t *r, const char *type, const uint8_t *p, size_t n) {
    httpd_resp_set_type(r, type);
    httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(r, "Cache-Control", "no-cache");
    return httpd_resp_send(r, (const char *)p, n);
  }
  static esp_err_t onPage(httpd_req_t *r) { return sendGz(r, "text/html; charset=utf-8", DASHBOARD_GZ, sizeof DASHBOARD_GZ); }
  static esp_err_t onSignals(httpd_req_t *r) { return sendGz(r, "application/json", SIGNALS_GZ, sizeof SIGNALS_GZ); }
  static esp_err_t onStatusPage(httpd_req_t *r) { return sendGz(r, "text/html; charset=utf-8", STATUS_GZ, sizeof STATUS_GZ); }
  static int statusJson(char *b, size_t cap) {
    Verdict v = Diag::judge(Can::facts());
    char h[64], e[64];
    int n = snprintf(b, cap,
      "{\"code\":\"%s\",\"title\":\"%s\",\"help\":\"%s\",\"state\":\"%s\",\"kbps\":%lu,\"frames\":%lu,\"frames_s\":%lu,"
      "\"heard_at\":\"%s\",\"errors_at\":\"%s\",\"bus_errors\":%lu,\"replies\":%lu,\"timeouts\":%lu,\"refused\":%lu,\"rx_alive\":%s,\"self_test\":\"%s\",\"up_s\":%lu,\"build\":\"%s\"}",
      v.code, v.title, v.help, Can::describe(), (unsigned long)Can::kbps, (unsigned long)Can::heard, (unsigned long)Can::framesPerSec,
      Can::perSpeed(Can::heardAt, h, sizeof h), Can::perSpeed(Can::errorsAt, e, sizeof e), (unsigned long)Can::busErrors, (unsigned long)Can::replies, (unsigned long)Can::timeouts, (unsigned long)Can::refused,
      Can::facts().rxAlive ? "true" : "false", Can::testText(), (unsigned long)(millis() / 1000), BUILD);
    return n > 0 && (size_t)n < cap ? n : 0;
  }
  static esp_err_t onLog(httpd_req_t *r) {
    httpd_resp_set_type(r, "text/plain; charset=utf-8");
    httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"xc70-dongle-log.txt\"");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    bool ok = Log::readAll([r](const char *p, size_t n) { return httpd_resp_send_chunk(r, p, n) == ESP_OK; });
    return ok ? httpd_resp_send_chunk(r, nullptr, 0) : ESP_FAIL;
  }
  static esp_err_t onStatus(httpd_req_t *r) {
    static char buf[1300];
    int n = statusJson(buf, sizeof buf);
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_send(r, buf, n);
  }
  static esp_err_t onLive(httpd_req_t *r) {
    static char buf[MSG_MAX];  // handlers all run in the one server task
    xSemaphoreTake(Can::lock, portMAX_DELAY);
    int n = Volvo::json(Can::values, millis(), false, buf, sizeof buf);
    xSemaphoreGive(Can::lock);
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_send(r, buf, n);
  }

  static void sendAck(const AckMsg &a) {
    char b[200];
    int n = snprintf(b, sizeof b, "{\"ack\":\"%s\",\"ok\":%s", CMD_NAME[a.cmd], a.ok ? "true" : "false");
    if (a.cmd == CMD_PAUSE) n += snprintf(b + n, sizeof b - n, ",\"paused\":%s", a.paused ? "true" : "false");
    if (a.err) n += snprintf(b + n, sizeof b - n, ",\"err\":\"%s\"", a.err);
    n += snprintf(b + n, sizeof b - n, "}");
    sendText(a.fd, b, n);
  }
  static void sendText(int fd, const char *s, size_t n) {
    if (httpd_ws_get_fd_info(server, fd) != HTTPD_WS_CLIENT_WEBSOCKET) return;
    httpd_ws_frame_t f = {};
    f.type = HTTPD_WS_TYPE_TEXT;
    f.payload = (uint8_t *)s;
    f.len = n;
    if (httpd_ws_send_frame_async(server, fd, &f) != ESP_OK) httpd_sess_trigger_close(server, fd);
  }

  static esp_err_t onSocket(httpd_req_t *r) {
    if (r->method == HTTP_GET) {  // just connected
      // Any page can open a WebSocket to the dongle, so only our own page (or an app, which sends no
      // Origin) may send car commands. Others can still read the values.
      char origin[64];
      esp_err_t e = httpd_req_get_hdr_value_str(r, "Origin", origin, sizeof origin);
      bool ok = e == ESP_ERR_NOT_FOUND || (e == ESP_OK && !strcmp(origin, "http://192.168.4.1"));
      r->sess_ctx = ok ? &trusted : &untrusted;
      r->free_ctx = [](void *) {};
      return ESP_OK;
    }
    uint8_t b[96];
    httpd_ws_frame_t f = {};
    if (httpd_ws_recv_frame(r, &f, 0) != ESP_OK || f.len >= sizeof b) return ESP_FAIL;
    f.payload = b;
    if (f.len && httpd_ws_recv_frame(r, &f, f.len) != ESP_OK) return ESP_FAIL;
    b[f.len] = 0;
    if (f.type != HTTPD_WS_TYPE_TEXT) return ESP_OK;
    int c = parseCommand((char *)b);
    if (c < 0) return ESP_OK;
    int fd = httpd_req_to_sockfd(r);
    CmdMsg m = {(Cmd)c, fd};
    if (r->sess_ctx != &trusted) sendAck({m.cmd, fd, false, false, "Open the dashboard at http://192.168.4.1 to use this."});
    else if (xQueueSend(Can::cmds, &m, 0) != pdTRUE) sendAck({m.cmd, fd, false, false, "Busy. Try again."});
    return ESP_OK;
  }

  // accepts exactly {"cmd":"<name>"}, with any spacing
  static int parseCommand(const char *s) {
    char t[96];
    size_t n = 0;
    for (; *s && n < sizeof t - 1; s++) if (!isspace((unsigned char)*s)) t[n++] = *s;
    t[n] = 0;
    for (int c = 0; c < CMD_COUNT; c++) {
      char want[48];
      snprintf(want, sizeof want, "{\"cmd\":\"%s\"}", CMD_NAME[c]);
      if (!strcmp(t, want)) return c;
    }
    return -1;
  }

  // runs in the server task, about every 100 ms
  static void push(void *) {
    AckMsg a;
    while (xQueueReceive(Can::acks, &a, 0) == pdTRUE) sendAck(a);
    size_t count = 8;
    int fds[8];
    bool any = false;
    if (httpd_get_client_list(server, &count, fds) != ESP_OK) count = 0;
    for (size_t i = 0; i < count; i++) any |= httpd_ws_get_fd_info(server, fds[i]) == HTTPD_WS_CLIENT_WEBSOCKET;
    if (any) {
      xSemaphoreTake(Can::lock, portMAX_DELAY);
      int n = Volvo::json(Can::values, millis(), true, msg, sizeof msg);
      xSemaphoreGive(Can::lock);
      if (n) for (size_t i = 0; i < count; i++) sendText(fds[i], msg, n);
      static uint32_t statusAt = 0;
      if (millis() - statusAt >= 1000) {  // why there is no data, for the dashboard's banner
        statusAt = millis();
        Verdict v = Diag::judge(Can::facts());
        n = snprintf(msg, sizeof msg, "{\"status\":{\"code\":\"%s\",\"title\":\"%s\"}}", v.code, v.title);
        for (size_t i = 0; i < count; i++) sendText(fds[i], msg, n);
      }
    }
    pushing = false;
  }

  static void loadPassword() {
    Preferences p;
    p.begin("dongle", false);
    if (p.getString("pass", pass, sizeof pass) < 8) {
      static const char SET[] = "abcdefghjkmnpqrstuvwxyz23456789";
      for (int i = 0; i < 10; i++) pass[i] = SET[esp_random() % (sizeof SET - 1)];
      pass[10] = 0;
      p.putString("pass", pass);
    }
    p.end();
  }

  static void startWeb() {
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP);
    loadPassword();  // after the radio is on, so esp_random is truly random
    WiFi.softAP(SSID, pass, 6, 0, 4);
    httpd_config_t c = HTTPD_DEFAULT_CONFIG();
    c.stack_size = 8192;
    c.max_open_sockets = 7;
    c.lru_purge_enable = true;
    c.send_wait_timeout = 1;  // a phone that walked away must not hold up the others
    c.core_id = 0;
    if (httpd_start(&server, &c) != ESP_OK) { Serial.println("# ERROR: web server did not start"); server = nullptr; return; }
    httpd_uri_t u = {};
    u.method = HTTP_GET;
    u.uri = "/";             u.handler = onPage;    httpd_register_uri_handler(server, &u);
    u.uri = "/signals.json"; u.handler = onSignals; httpd_register_uri_handler(server, &u);
    u.uri = "/live.json";    u.handler = onLive;    httpd_register_uri_handler(server, &u);
    u.uri = "/status";       u.handler = onStatusPage; httpd_register_uri_handler(server, &u);
    u.uri = "/status.json";  u.handler = onStatus;  httpd_register_uri_handler(server, &u);
    u.uri = "/log.txt";      u.handler = onLog;     httpd_register_uri_handler(server, &u);
    u.uri = "/ws";           u.handler = onSocket;  u.is_websocket = true; httpd_register_uri_handler(server, &u);
  }

  static void printInfo() {
    Serial.printf("# Wi-Fi: %s   password: %s   then open http://192.168.4.1\n", SSID, pass);
  }
  static void printStatus() {
    Serial.printf("# %s | frames %lu, replies %lu, timeouts %lu, refused %lu, bus errors %lu | phones %d | free memory %lu\n",
                  Can::describe(), (unsigned long)Can::heard, (unsigned long)Can::replies, (unsigned long)Can::timeouts,
                  (unsigned long)Can::refused, (unsigned long)Can::busErrors, WiFi.softAPgetStationNum(), (unsigned long)ESP.getFreeHeap());
  }

  static void console() {
    static char line[80];
    static size_t n = 0;
    while (Serial.available()) {
      char c = Serial.read();
      if (c != '\n' && c != '\r') { if (n < sizeof line - 1) line[n++] = c; continue; }
      line[n] = 0;
      if (n == 0) continue;
      n = 0;
      if (!strcmp(line, "r")) { Can::rawLog = !Can::rawLog; Serial.printf("# raw frames %s\n", Can::rawLog ? "on" : "off"); }
      else if (!strcmp(line, "s")) printStatus();
      else if (!strcmp(line, "w")) printInfo();
      else if (!strcmp(line, "l")) { Log::readAll([](const char *p, size_t n) { Serial.write((const uint8_t *)p, n); return true; }); Serial.println("# end of log"); }
      else if (!strcmp(line, "t")) Can::testWanted = true;
      else if (!strcmp(line, "h")) Can::holdWanted = true;
      else if (!strcmp(line, "f")) Can::fastWanted = true;
      else if (!strncmp(line, "p ", 2)) setPassword(line + 2);
      else Serial.println("# r = show requests and replies, s = status, w = Wi-Fi details, t = test the CAN board's wiring (not in the car), h = hold D21 low then high for 20 s each, to measure, f = switch D21 fast for 60 s (h and f never in the car), l = print the saved log, p <new password> = change the Wi-Fi password");
    }
  }
  static void setPassword(const char *s) {
    size_t n = strlen(s);
    if (n < 8 || n > 63) { Serial.println("# the password needs 8 to 63 characters"); return; }
    Preferences p;
    p.begin("dongle", false);
    p.putString("pass", s);
    p.end();
    Serial.println("# saved, restarting");
    delay(200);
    ESP.restart();
  }

  // OBD2 pin 16 is always live, so sleep when the car does. Wakes every few seconds to look at the bus.
  static void sleepNow() {
    esp_sleep_enable_timer_wakeup(SLEEP_CHECK_S * 1000000ULL);
    esp_deep_sleep_start();
  }
  static void staySleepingIfQuiet() {
    if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) return;
    pinMode(Can::RX, INPUT_PULLUP);
    uint32_t t = millis();
    int edges = 0, last = 1;
    while (millis() - t < 60 && edges < 20) {
      int v = gpio_get_level(Can::RX);
      edges += v != last;
      last = v;
    }
    if (edges < 20) sleepNow();
  }

  static void setup() {
    staySleepingIfQuiet();
    Serial.setTxBufferSize(4096);
    Serial.begin(115200);
    Serial.println("\n# XC70 dongle, live_data");
    Log::begin();
    Log::line("start, firmware %s, reset reason %d", BUILD, (int)esp_reset_reason());
    Can::loadTest();
    Can::start();
    startWeb();
    printInfo();
    lastPhone = millis();
  }

  // A line whenever the verdict changes, and the counters every 5 s in the first 2 minutes, then every
  // minute. Nothing is written while nothing changes.
  static void keepLog(uint32_t now) {
    static uint32_t at = 0, lineAt = 0, flushAt = 0, lastSum = 0;
    static const char *code = "";
    static int phones = 0;
    if (now - at >= 500) {
      at = now;
      Verdict v = Diag::judge(Can::facts());
      uint32_t sum = Can::heard + Can::replies + Can::timeouts + Can::refused + Can::busErrors;
      bool changed = strcmp(v.code, code) != 0;
      if (changed) { code = v.code; Log::line("== %s: %s", v.code, v.title); }
      if (changed || (sum != lastSum && now - lineAt >= (now < 120000 ? 5000u : 60000u))) {
        lineAt = now;
        lastSum = sum;
        Log::line("%lu kbps, heard %lu (%lu/s), unreadable %lu, answers %lu, no answer %lu, refused %lu, D22 %s, last self-test %s",
                  (unsigned long)Can::kbps, (unsigned long)Can::heard, (unsigned long)Can::framesPerSec, (unsigned long)Can::busErrors,
                  (unsigned long)Can::replies, (unsigned long)Can::timeouts, (unsigned long)Can::refused, Can::facts().rxAlive ? "high" : "stuck low", Can::testText());
        char h[64], e[64];
        if (sum) Log::line("heard at %s | unreadable at %s", Can::perSpeed(Can::heardAt, h, sizeof h), Can::perSpeed(Can::errorsAt, e, sizeof e));
      }
      int p = WiFi.softAPgetStationNum();
      if (p != phones) { phones = p; Log::line("phones connected: %d", p); }
    }
    if (now - flushAt >= 2000) { flushAt = now; Log::flush(); }
  }

  static void loop() {
    static uint32_t pushAt = 0, statusAt = 0;
    uint32_t now = millis();
    console();
    if (server && !pushing && now - pushAt >= 100) {
      pushAt = now;
      pushing = true;
      if (httpd_queue_work(server, push, nullptr) != ESP_OK) pushing = false;
    }
    if (now - statusAt >= 5000) { statusAt = now; if (!Can::rawLog) printStatus(); }
    keepLog(now);
    if (WiFi.softAPgetStationNum() > 0) lastPhone = now;
    if (now - lastPhone > SLEEP_AFTER_MS && Can::since(Can::lastTraffic, now) > SLEEP_AFTER_MS) {
      Serial.println("# the car is asleep and no phone is connected: sleeping");
      Log::line("sleeping");
      Log::flush();
      Serial.flush();
      sleepNow();
    }
    delay(5);
  }
};
