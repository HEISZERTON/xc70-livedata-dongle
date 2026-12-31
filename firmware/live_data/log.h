// A small log in the ESP32's own flash, so a car test can be read afterwards. One file per power-up,
// kept across power loss. Lines wait in memory and are written every 2 seconds, and only when there is
// something new. Size and number of files are limited, so it can't fill or wear out the flash.
#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <stdarg.h>

struct Log {
  static constexpr size_t FILE_MAX = 80 * 1024, BUF = 8192;
  static constexpr int KEEP = 10;

  inline static SemaphoreHandle_t bufLock = nullptr, fileLock = nullptr;
  inline static char buf[BUF];
  inline static size_t used = 0, written = 0;
  inline static uint32_t dropped = 0;
  inline static bool on = false;
  inline static char path[24] = "";

  static void begin() {
    bufLock = xSemaphoreCreateMutex();
    fileLock = xSemaphoreCreateMutex();
    if (!LittleFS.begin(true)) { Serial.println("# log: the flash storage did not start, no log this time"); return; }
    int lo, hi, count;
    range(lo, hi, count);
    while (count >= KEEP) {
      char p[24];
      name(p, lo);
      if (!LittleFS.remove(p)) break;
      range(lo, hi, count);
    }
    name(path, hi + 1);
    on = true;
  }
  static void name(char *p, int n) { snprintf(p, 24, "/%06d.txt", n); }

  static void range(int &lo, int &hi, int &count) {
    lo = 0; hi = 0; count = 0;
    File d = LittleFS.open("/");
    while (File f = d.openNextFile()) {
      int n = atoi(f.name());
      if (n <= 0) continue;
      if (!count || n < lo) lo = n;
      if (n > hi) hi = n;
      count++;
    }
  }

  // Never waits for the flash. Drops the line when the buffer or the file is full.
  static void line(const char *fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vline(fmt, a);
    va_end(a);
  }
  static void say(const char *fmt, ...) {  // to the log and the USB console
    char s[320];
    va_list a;
    va_start(a, fmt);
    vsnprintf(s, sizeof s, fmt, a);
    va_end(a);
    Serial.printf("# %s\n", s);
    line("%s", s);
  }
  static void vline(const char *fmt, va_list a) {
    if (!on) return;
    char s[360];
    uint32_t ms = millis();
    int n = snprintf(s, sizeof s, "%lu.%03lu ", (unsigned long)(ms / 1000), (unsigned long)(ms % 1000));
    int m = vsnprintf(s + n, sizeof s - n - 1, fmt, a);
    n = min(n + max(m, 0), (int)sizeof s - 2);
    s[n++] = '\n';
    xSemaphoreTake(bufLock, portMAX_DELAY);
    if (used + n <= BUF && written + used + n <= FILE_MAX) { memcpy(buf + used, s, n); used += n; }
    else dropped++;
    xSemaphoreGive(bufLock);
  }

  static void flush() {
    if (!on) return;
    static char out[BUF];
    xSemaphoreTake(fileLock, portMAX_DELAY);
    xSemaphoreTake(bufLock, portMAX_DELAY);
    size_t n = used;
    memcpy(out, buf, n);
    used = 0;
    written += n;
    xSemaphoreGive(bufLock);
    if (n) {
      File f = LittleFS.open(path, "a");
      if (!f || f.write((const uint8_t *)out, n) != n) { on = false; Serial.println("# log: writing failed, logging stopped"); }
    }
    xSemaphoreGive(fileLock);
  }

  // Hands every file, oldest first, to send(data, length) until it returns false.
  template <class F> static bool readAll(F send) {
    if (!bufLock) return true;
    flush();
    int lo, hi, count;
    range(lo, hi, count);
    static char chunk[1024];
    for (int i = lo; count && i <= hi; i++) {
      char p[24];
      name(p, i);
      if (!LittleFS.exists(p)) continue;
      File f = LittleFS.open(p, "r");
      int h = snprintf(chunk, sizeof chunk, "\n===== power-up %d =====\n", i);
      if (!send(chunk, h)) return false;
      while (size_t n = f.read((uint8_t *)chunk, sizeof chunk)) if (!send(chunk, n)) return false;
    }
    return true;
  }
};
