// Volvo P2 diagnostic requests, reply reassembly and decoding. No Arduino code in here, so the same
// file is compiled and tested on a PC (firmware/tests).
// Derived from vtl/volvo-ddd by way of app/signals.json, GPL-3.0.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>

static const uint32_t TESTER_ID = 0x000FFFFE;  // every request goes out on this 29-bit ID
static const uint32_t REPLY_TIMEOUT_MS = 50;

enum Mod : uint8_t { ECM, TCM, DEM, MOD_COUNT };
static const uint8_t  MOD_REQ[MOD_COUNT]   = {0x7A, 0x6E, 0x1A};
static const uint32_t MOD_REPLY[MOD_COUNT] = {0x01200021, 0x01200005, 0x01204001};

enum Kind : uint8_t { NUM, BOOL, TEXT };

// One row per value sent to the phone. Same ids as app/signals.json (firmware/tests checks this).
#define VALUE_LIST(X) \
  X(rpm, NUM, 0) X(boost, NUM, 3) X(boost_abs, NUM, 1) X(baro, NUM, 1) X(coolant, NUM, 1) X(iat, NUM, 1) \
  X(throttle, NUM, 1) X(maf, NUM, 1) X(stft, NUM, 1) X(ltft_lo, NUM, 2) X(ltft_mid, NUM, 1) X(ltft_hi, NUM, 1) \
  X(fuel_pressure, NUM, 1) X(fuel_pump, NUM, 1) X(tcv, NUM, 1) X(ign, NUM, 1) X(vvt_in, NUM, 1) X(vvt_ex, NUM, 1) \
  X(fan, NUM, 1) X(misfires, NUM, 0) X(ac_pressure, NUM, 0) X(ac_comp, BOOL, 0) X(gear, TEXT, 0) X(selector, TEXT, 0) \
  X(atf, NUM, 0) X(gear_ratio, NUM, 3) X(torque, NUM, 0) X(torque_red, NUM, 0) X(slt, NUM, 0) X(sls, NUM, 0) \
  X(slu, NUM, 0) X(s1, BOOL, 0) X(s2, BOOL, 0) X(s3, BOOL, 0) X(s4, BOOL, 0) X(s5, BOOL, 0) X(speed, NUM, 1) \
  X(wheel_fl, NUM, 1) X(wheel_fr, NUM, 1) X(wheel_rl, NUM, 1) X(wheel_rr, NUM, 1) X(haldex_oil_temp, NUM, 0) \
  X(haldex_oil_pressure, NUM, 2) X(haldex_pump, NUM, 0) X(haldex_solenoid, NUM, 0) X(can_rate, NUM, 0)

enum Val : uint8_t {
#define X(id, kind, dp) V_##id,
  VALUE_LIST(X)
#undef X
  V_COUNT
};
struct ValInfo { const char *id; Kind kind; uint8_t dp; };
static const ValInfo VAL[V_COUNT] = {
#define X(id, kind, dp) {#id, kind, dp},
  VALUE_LIST(X)
#undef X
};

struct Values {
  float num[V_COUNT];
  const char *text[V_COUNT];
  uint32_t at[V_COUNT];   // when it was last read
  bool have[V_COUNT];
  bool dirty[V_COUNT];    // changed hands since the last push to the phone
  uint32_t gearKnownAt;

  Values() { memset(this, 0, sizeof *this); }
  void set(int v, float x, uint32_t now) { num[v] = x; at[v] = now; have[v] = dirty[v] = true; }
  void setText(int v, const char *s, uint32_t now) { text[v] = s; set(v, 0, now); }
  bool fresh(int v, uint32_t now, uint32_t maxAge) const { return have[v] && now - at[v] <= maxAge; }
};

struct Request { Mod mod; uint8_t len; uint8_t req[4]; uint16_t everyMs; uint8_t need; };  // need = reply bytes used
#define REQUEST_LIST(X) \
  X(rpm,       ECM, 100, 7,  0xA6, 0x10, 0x93, 0x01) X(boost_abs,     ECM, 75, 7,   0xA6, 0x10, 0xEF, 0x01) \
  X(throttle,  ECM, 100, 6,  0xA6, 0x10, 0x4E, 0x01) X(baro,          ECM, 2000, 6, 0xA6, 0x10, 0x05, 0x01) \
  X(coolant,   ECM, 1000, 6, 0xA6, 0x10, 0xB8, 0x01) X(iat,           ECM, 1000, 6, 0xA6, 0x10, 0xAF, 0x01) \
  X(maf,       ECM, 500, 7,  0xA6, 0x10, 0x9A, 0x01) X(stft,          ECM, 500, 7,  0xA6, 0x10, 0x51, 0x01) \
  X(ltft_lo,   ECM, 2000, 7, 0xA6, 0x11, 0x4C, 0x01) X(ltft_mid,      ECM, 2000, 7, 0xA6, 0x11, 0x4E, 0x01) \
  X(ltft_hi,   ECM, 2000, 7, 0xA6, 0x11, 0x50, 0x01) X(fuel_pressure, ECM, 500, 7,  0xA6, 0x15, 0x7D, 0x01) \
  X(fuel_pump, ECM, 500, 7,  0xA6, 0x15, 0x83, 0x01) X(tcv,           ECM, 500, 6,  0xA6, 0x10, 0x2D, 0x01) \
  X(ign,       ECM, 500, 6,  0xA6, 0x10, 0x2C, 0x01) X(vvt_in,        ECM, 500, 7,  0xA6, 0x13, 0x63, 0x01) \
  X(vvt_ex,    ECM, 500, 7,  0xA6, 0x13, 0x62, 0x01) X(fan,           ECM, 2000, 6, 0xA6, 0x12, 0x48, 0x01) \
  X(misfires,  ECM, 2000, 7, 0xA6, 0x10, 0xAD, 0x01) X(ac_pressure,   ECM, 2000, 6, 0xA6, 0x10, 0x01, 0x01) \
  X(ac_comp,   ECM, 2000, 6, 0xA6, 0x10, 0x02, 0x01) \
  X(s1, TCM, 100, 5, 0xA5, 0x06, 0x01) X(s2, TCM, 100, 5, 0xA5, 0x07, 0x01) X(s3, TCM, 100, 5, 0xA5, 0x20, 0x01) \
  X(s4, TCM, 100, 5, 0xA5, 0x21, 0x01) X(s5, TCM, 100, 5, 0xA5, 0x22, 0x01) \
  X(selector,  TCM, 250, 6,  0xA5, 0x01, 0x01) X(atf,    TCM, 1000, 8, 0xA5, 0x0C, 0x01) \
  X(gear_ratio, TCM, 500, 6, 0xA5, 0x93, 0x01) X(torque, TCM, 500, 8,  0xA5, 0x15, 0x01) \
  X(slt, TCM, 500, 6, 0xA5, 0xB2, 0x01) X(sls, TCM, 500, 6, 0xA5, 0xB3, 0x01) X(slu, TCM, 500, 6, 0xA5, 0xB4, 0x01) \
  X(wheel_fl,            DEM, 100, 14, 0xA6, 0x00, 0x06, 0x01) X(haldex_oil_temp, DEM, 1000, 6, 0xA6, 0x00, 0x02, 0x01) \
  X(haldex_oil_pressure, DEM, 500, 6,  0xA6, 0x00, 0x03, 0x01) X(haldex_pump,     DEM, 500, 9,  0xA6, 0x00, 0x05, 0x01)

enum Req : uint8_t {
#define X(id, mod, every, need, ...) R_##id,
  REQUEST_LIST(X)
#undef X
  R_COUNT
};
static const Request REQ[R_COUNT] = {
#define X(id, mod, every, need, ...) {mod, (uint8_t)sizeof((const uint8_t[]){__VA_ARGS__}), {__VA_ARGS__}, every, need},
  REQUEST_LIST(X)
#undef X
};
static const uint8_t REQ_VAL[R_COUNT] = {
#define X(id, ...) V_##id,
  REQUEST_LIST(X)
#undef X
};

struct Volvo {
  static void buildRequest(int r, uint8_t out[8]) {
    memset(out, 0, 8);
    out[0] = 0xC8 + REQ[r].len + 1;
    out[1] = MOD_REQ[REQ[r].mod];
    memcpy(out + 2, REQ[r].req, REQ[r].len);
  }

  static int modByReplyId(uint32_t id) {
    for (int m = 0; m < MOD_COUNT; m++) if (MOD_REPLY[m] == id) return m;
    return -1;
  }

  // which request a reply's first frame answers, or -1. The A6 test is volvo-ddd's: it deliberately
  // doesn't look at byte 2, so we only rule out 0x7F (request refused) there.
  static int matchReply(int mod, const uint8_t *b) {
    if (b[2] == 0x7F) return -1;
    for (int r = 0; r < R_COUNT; r++) {
      if (REQ[r].mod != mod) continue;
      const uint8_t *q = REQ[r].req;
      if (q[0] == 0xA5 ? (b[2] == 0xE5 && b[3] == q[1]) : (b[3] == q[1] && b[4] == q[2])) return r;
    }
    return -1;
  }

  static int u16(const uint8_t *b, int i) { return 256 * b[i] + b[i + 1]; }
  static int s16(const uint8_t *b, int i) { return (int16_t)u16(b, i); }

  static void decode(int r, const uint8_t *b, Values &v, uint32_t now) {
    float x = 0;
    switch (r) {
      case R_rpm:           x = u16(b, 5) / 4.0f; break;
      case R_boost_abs:     x = u16(b, 5) / 256.0f; break;
      case R_throttle: case R_fan: x = b[5] * 100 / 255.0f; break;
      case R_baro:          x = b[5] * 0.5f; break;
      case R_coolant: case R_iat: x = b[5] * 0.75f - 48; break;
      case R_maf:           x = s16(b, 5) * 0.1f; break;
      case R_stft:          x = (u16(b, 5) * 2 / 65535.0f - 1) * 100; break;
      case R_ltft_lo:       x = s16(b, 5) * 0.046875f; break;
      case R_ltft_mid: case R_ltft_hi: x = s16(b, 5) * 0.003052f; break;
      case R_fuel_pressure: x = s16(b, 5) * 0.072479248f - 69; break;
      case R_fuel_pump:     x = s16(b, 5) * 0.0015287890625f; break;
      case R_tcv: case R_ign: x = b[5] * 0.75f; break;
      case R_vvt_in: case R_vvt_ex: x = s16(b, 5) * 0.0390625f; break;
      case R_misfires:      x = u16(b, 5); break;
      case R_ac_pressure:   x = b[5] * 13.54f - 176; break;
      case R_ac_comp:       x = b[5] & 1; break;
      case R_s1: case R_s2: case R_s3: case R_s4: case R_s5: x = b[4] != 0; break;
      case R_selector: {
        static const char *const POS[] = {"P", "R", "N", "D"};
        v.setText(V_selector, POS[b[5] & 3], now);
        return;
      }
      case R_atf:           x = s16(b, 6); break;
      case R_gear_ratio:    x = u16(b, 4) == 0xFFFF ? 0 : u16(b, 4) * 0.001f; break;
      case R_torque:        x = s16(b, 6); v.set(V_torque_red, s16(b, 4), now); break;
      case R_slt: case R_sls: case R_slu: x = s16(b, 4); break;
      case R_wheel_fl:
        x = u16(b, 8) * 0.0156f;
        v.set(V_wheel_fr, u16(b, 6) * 0.0156f, now);
        v.set(V_wheel_rr, u16(b, 10) * 0.0156f, now);
        v.set(V_wheel_rl, u16(b, 12) * 0.0156f, now);
        break;
      case R_haldex_oil_temp:     x = (int8_t)b[5]; break;
      case R_haldex_oil_pressure: x = b[5] * 0.0164f; break;
      case R_haldex_pump:   x = s16(b, 5); v.set(V_haldex_solenoid, s16(b, 7), now); break;
      default: return;
    }
    v.set(REQ_VAL[r], x, now);
    computed(r, v, now);
  }

  static void computed(int r, Values &v, uint32_t now) {
    if ((r == R_boost_abs || r == R_baro) && v.fresh(V_boost_abs, now, 1000) && v.fresh(V_baro, now, 15000))
      v.set(V_boost, (v.num[V_boost_abs] - v.num[V_baro]) / 100, now);
    if (r == R_wheel_fl)
      v.set(V_speed, (v.num[V_wheel_fl] + v.num[V_wheel_fr] + v.num[V_wheel_rl] + v.num[V_wheel_rr]) / 4, now);
    if (r >= R_s1 && r <= R_s5) {
      int bits = 0;
      for (int i = V_s1; i <= V_s5; i++) {
        if (!v.fresh(i, now, 1000)) return;
        bits = bits << 1 | (v.num[i] != 0);
      }
      const char *g = gearName(bits);
      if (g) { v.gearKnownAt = now; v.setText(V_gear, g, now); }
      // The five solenoids are read one after another, so a pattern can be mixed for a moment during a
      // shift. Keep the last gear for half a second before admitting we don't know.
      else if (!v.have[V_gear] || now - v.gearKnownAt > 500) v.setText(V_gear, "?", now);
    }
  }

  static const char *gearName(int bits) {  // S1..S5 as bits 4..0
    switch (bits) {
      case 0b00000: return "N";
      case 0b00101: return "R";
      case 0b11100: return "1";
      case 0b00100: return "2";
      case 0b00110: return "3";
      case 0b00010: return "4";
      case 0b01010: return "5";
      default: return nullptr;
    }
  }

  static bool stopped(const Values &v, uint32_t now) {  // unknown counts as moving
    for (int w : {V_wheel_fl, V_wheel_fr, V_wheel_rl, V_wheel_rr})
      if (!v.fresh(w, now, 1000) || !(v.num[w] < 1.0f)) return false;
    return true;
  }

  // Writes {"t":..,"v":{..}} and returns its length, or 0 if it doesn't fit.
  static int json(Values &v, uint32_t now, bool onlyDirty, char *out, size_t cap) {
    size_t n = snprintf(out, cap, "{\"t\":%lu,\"v\":{", (unsigned long)now);
    bool first = true;
    for (int i = 0; i < V_COUNT; i++) {
      if (onlyDirty ? !v.dirty[i] : !v.fresh(i, now, 5000)) continue;
      char val[24];
      if (VAL[i].kind == TEXT) snprintf(val, sizeof val, "\"%s\"", v.text[i]);
      else if (VAL[i].kind == BOOL) strcpy(val, v.num[i] != 0 ? "true" : "false");
      else snprintf(val, sizeof val, "%.*f", VAL[i].dp, v.num[i]);
      if (n < cap) n += snprintf(out + n, cap - n, "%s\"%s\":%s", first ? "" : ",", VAL[i].id, val);
      first = false;
      if (onlyDirty) v.dirty[i] = false;
    }
    if (n < cap) n += snprintf(out + n, cap - n, "}}");
    return n < cap ? (int)n : 0;
  }
};

// Joins multi-frame replies. Header byte: bit 7 = first frame, bit 6 = last frame, bits 0-2 = number of
// bytes that follow (first and last frames) or a counter (frames in between, which are always full).
// The buffer starts with the first frame's 8 bytes, header included, so b[n] is volvo-ddd's bytes[n].
struct Reassembler {
  uint8_t buf[64];
  int len = 0;
  bool active = false;
  // true when a whole reply is in buf[0..len)
  bool feed(const uint8_t *d, int dlc) {
    if (dlc != 8) return false;
    if (d[0] & 0x80) {
      memcpy(buf, d, 8);
      len = 8;
      active = true;
    } else {
      if (!active) return false;
      int n = (d[0] & 0x40) ? (d[0] & 7) : 7;
      if (len + n > (int)sizeof buf) { active = false; return false; }
      memcpy(buf + len, d + 1, n);
      len += n;
    }
    if (!(d[0] & 0x40)) return false;
    active = false;
    return true;
  }
};

// Decides what to ask next: one request in flight per module, most overdue first within a priority.
struct Scheduler {
  uint32_t due[R_COUNT], sentAt[MOD_COUNT];
  uint8_t misses[R_COUNT];
  int inFlight[MOD_COUNT];

  Scheduler() { reset(0); }
  void reset(uint32_t now) {
    for (int r = 0; r < R_COUNT; r++) { due[r] = now; misses[r] = 0; }
    for (int m = 0; m < MOD_COUNT; m++) { inFlight[m] = -1; sentAt[m] = 0; }
  }
  static int tier(int r) { return REQ[r].everyMs <= 100 ? 0 : REQ[r].everyMs <= 500 ? 1 : 2; }

  void expire(uint32_t now) {
    for (int m = 0; m < MOD_COUNT; m++)
      if (inFlight[m] >= 0 && now - sentAt[m] > REPLY_TIMEOUT_MS) missed(inFlight[m], now);
  }
  // no answer, or refused: a value this car doesn't have is asked for only every 10 s
  void missed(int r, uint32_t now) {
    if (misses[r] < 255) misses[r]++;
    if (misses[r] >= 10) due[r] = now + 10000;
    if (inFlight[REQ[r].mod] == r) inFlight[REQ[r].mod] = -1;
  }
  void answered(int r) {
    misses[r] = 0;
    if (inFlight[REQ[r].mod] == r) inFlight[REQ[r].mod] = -1;
  }
  int next(uint32_t now) const {
    int best = -1, bestTier = 9;
    int32_t bestLate = 0;
    for (int r = 0; r < R_COUNT; r++) {
      int32_t late = (int32_t)(now - due[r]);
      if (late < 0 || inFlight[REQ[r].mod] >= 0) continue;
      int t = tier(r);
      if (t && late > REQ[r].everyMs) t = 0;  // waited a whole extra period: stop letting others go first
      if (t < bestTier || (t == bestTier && late > bestLate)) { best = r; bestTier = t; bestLate = late; }
    }
    return best;
  }
  void sent(int r, uint32_t now) {
    inFlight[REQ[r].mod] = r;
    sentAt[REQ[r].mod] = now;
    due[r] = now + REQ[r].everyMs;
  }
  void notSent(int r, uint32_t now) {  // lost arbitration: nothing reached the car, ask again right away
    if (inFlight[REQ[r].mod] == r) { inFlight[REQ[r].mod] = -1; due[r] = now; }
  }
};
