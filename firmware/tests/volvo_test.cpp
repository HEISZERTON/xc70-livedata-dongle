#include "../live_data/volvo.h"
#include "../live_data/diag.h"
#include <iostream>
#include <sstream>
#include <string>

static const char *MODS[] = {"ECM", "TCM", "DEM"};
static const char *REQ_ID[] = {
#define X(id, ...) #id,
  REQUEST_LIST(X)
#undef X
};
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static void wheels(Values &v, float a, float b, float c, float d, uint32_t t) {
  v.set(V_wheel_fl, a, t); v.set(V_wheel_fr, b, t); v.set(V_wheel_rl, c, t); v.set(V_wheel_rr, d, t);
}

static int verdicts() {
  auto is = [](Facts f, const char *code) { return !strcmp(Diag::judge(f).code, code); };
  {  // a failed self-test explains silence, but never hides something the dongle does hear
    Facts t = {};
    t.kbps = 500; t.rxAlive = true; t.testFailed = true;
    CHECK(is(t, "failed_test"));
    t.errorsNow = true; CHECK(is(t, "garbled"));
    t.framesNow = true; CHECK(is(t, "checking"));
  }
  {
    Pulses p;
    char t[260];
    p.add(true, 2050); p.add(true, 1900); p.add(true, 4000); p.add(true, 99000); p.add(false, 600);
    Pulses::text(p.low, t, sizeof t); CHECK(!strcmp(t, "2.0:2 4.0:1 12+:1"));
    Pulses::text(p.high, t, sizeof t); CHECK(!strcmp(t, "0.5:1"));
    for (auto &x : p.low) x = 600;
    CHECK(Pulses::text(p.low, t, sizeof t) < (int)sizeof t);
  }
  Facts f = {};
  f.kbps = 500;
  CHECK(is(f, "no_transceiver"));
  f.errorsNow = true; CHECK(is(f, "no_transceiver"));
  f.rxAlive = true; CHECK(is(f, "garbled"));
  f.errorsNow = false; CHECK(is(f, "silent"));
  f.framesNow = true; CHECK(is(f, "checking"));
  f.kbps = 125; CHECK(is(f, "low_speed_bus"));
  f.kbps = 250; CHECK(is(f, "wrong_speed"));
  f.kbps = 500; f.reading = true; CHECK(is(f, "no_reply"));
  f.repliesNow = true; CHECK(is(f, "ok"));
  f.paused = true; CHECK(is(f, "paused"));
  f.otherTester = true; CHECK(is(f, "other_tester"));
  f = {}; f.fault = f.rxAlive = true; CHECK(is(f, "fault"));
  // these strings go into JSON as they are, and the status reply has a fixed buffer
  for (int bits = 0; bits < 512; bits++) for (uint32_t k : {125u, 250u, 500u}) {
    Facts g = {!!(bits & 1), !!(bits & 2), !!(bits & 4), !!(bits & 8), !!(bits & 16), k, !!(bits & 32), !!(bits & 64), !!(bits & 128), !!(bits & 256)};
    Verdict v = Diag::judge(g);
    CHECK(strlen(v.title) + strlen(v.help) < 420);
    for (const char *s : {v.title, v.help}) CHECK(!strpbrk(s, "\"\\\n"));
  }
  return 0;
}

static int logic() {
  if (verdicts()) return 1;
  char j[2560];
  { // standstill: all four, fresh, under 1 km/h, across the millis() rollover too
    Values v;
    CHECK(!Volvo::stopped(v, 100));
    wheels(v, 0, 0, 0, 0, 5000);
    CHECK(Volvo::stopped(v, 5500)); CHECK(!Volvo::stopped(v, 6100));
    for (int i : {V_wheel_fl, V_wheel_fr, V_wheel_rl, V_wheel_rr}) {
      wheels(v, 0, 0.9f, 0, 0, 5000); v.num[i] = 1.0f; CHECK(!Volvo::stopped(v, 5000));
    }
    wheels(v, 0, 0, 0, NAN, 5000); CHECK(!Volvo::stopped(v, 5000));
    wheels(v, 0, 0, 0, 0, 0xFFFFFFF0u); CHECK(Volvo::stopped(v, 10));
  }
  { // gears, boost, speed
    const struct { const char *s, *g; } G[] = {{"00000","N"},{"00101","R"},{"11100","1"},{"00100","2"},{"00110","3"},{"00010","4"},{"01010","5"}};
    Values v;
    uint32_t t = 1000;
    auto feed = [&](const char *s) { for (int i = 0; i < 5; i++) { uint8_t b[16] = {}; b[4] = s[i] - '0'; Volvo::decode(R_s1 + i, b, v, t); } };
    for (auto &g : G) { feed(g.s); CHECK(!strcmp(v.text[V_gear], g.g)); t += 100; }
    feed("11111"); CHECK(!strcmp(v.text[V_gear], "5"));
    t += 700; feed("11111"); CHECK(!strcmp(v.text[V_gear], "?"));
    uint8_t b[16] = {}; b[5] = 200; Volvo::decode(R_baro, b, v, t); CHECK(!v.have[V_boost]);
    b[5] = 0x96; b[6] = 0; Volvo::decode(R_boost_abs, b, v, t); CHECK(fabsf(v.num[V_boost] - 0.5f) < 1e-4);
    uint8_t w[16] = {}; w[6] = w[8] = w[10] = w[12] = 0x10; Volvo::decode(R_wheel_fl, w, v, t); CHECK(fabsf(v.num[V_speed] - 63.8976f) < 0.01);
  }
  { // odd frames never produce a reply
    Reassembler r;
    const uint8_t last[8] = {0x4E, 1, 2, 3, 4, 5, 6, 7}, start[8] = {0x8F}, mid[8] = {0x09};
    CHECK(!r.feed(last, 8)); CHECK(!r.feed(start, 5)); CHECK(!r.feed(start, 8));
    for (int i = 0; i < 40; i++) CHECK(!r.feed(mid, 8));
    CHECK(!r.feed(last, 8));
    CHECK(!r.feed(start, 8)); CHECK(!r.feed(mid, 8)); CHECK(r.feed(last, 8)); CHECK(r.len == 21);
    const uint8_t no[8] = {0xCB, 0x7A, 0x7F, 0x10, 0x93}; CHECK(Volvo::matchReply(ECM, no) == -1);
  }
  { // everything at its widest fits in one message
    Values v;
    for (int i = 0; i < V_COUNT; i++) { v.set(i, -32768.123f, 1); v.text[i] = "?"; }
    int n = Volvo::json(v, 0xFFFFFFFFu, true, j, sizeof j); CHECK(n > 0 && n < 1700);
    CHECK(!strcmp((Volvo::json(v, 5, true, j, sizeof j), j), "{\"t\":5,\"v\":{}}"));
    v.set(V_rpm, 1, 1); CHECK(Volvo::json(v, 5, true, j, 12) == 0);
  }
  // 30 s of polling a simulated car
  for (int replyMs : {5, 12, 20}) {
    Scheduler s;
    int count[R_COUNT] = {}, sends = 0;
    uint32_t back[MOD_COUNT] = {}, lastSend = 0;
    for (uint32_t t = 1; t <= 30000; t++) {
      for (int m = 0; m < MOD_COUNT; m++)
        if (s.inFlight[m] >= 0 && t >= back[m] && s.inFlight[m] != R_fan) { count[s.inFlight[m]]++; s.answered(s.inFlight[m]); }
      s.expire(t);
      int r = t - lastSend >= 3 ? s.next(t) : -1;
      if (r >= 0) { CHECK(s.inFlight[REQ[r].mod] < 0); s.sent(r, t); back[REQ[r].mod] = t + replyMs; lastSend = t; sends++; }
    }
    float worst = 1;
    const char *who = "";
    for (int r = 0; r < R_COUNT; r++) {
      if (r == R_fan) continue;
      float got = count[r] * REQ[r].everyMs / 30000.0f;
      if (got < worst) { worst = got; who = REQ_ID[r]; }
    }
    CHECK(count[R_fan] == 0 && s.misses[R_fan] >= 10 && s.misses[R_fan] < 14);  // unanswered: backed off
    printf("replies in %2d ms: %d requests/s, rpm %.1f/s, boost %.1f/s, s1 %.1f/s, slowest value (%s) gets %.0f%% of its planned rate\n",
           replyMs, sends / 30, count[R_rpm] / 30.0, count[R_boost_abs] / 30.0, count[R_s1] / 30.0, who, worst * 100);
    CHECK(worst > (replyMs <= 12 ? 0.75f : 0.35f));
  }
  puts("logic checks passed");
  return 0;
}

int main(int argc, char **argv) {
  std::string what = argc > 1 ? argv[1] : "";
  if (what == "values") {
    const char *K[] = {"num", "bool", "text"};
    for (auto &v : VAL) printf("%s %s %d\n", v.id, K[v.kind], v.dp);
  } else if (what == "requests") {
    for (int r = 0; r < R_COUNT; r++) {
      uint8_t d[8];
      Volvo::buildRequest(r, d);
      printf("%s %s %d %d ", REQ_ID[r], MODS[REQ[r].mod], REQ[r].everyMs, REQ[r].need);
      for (uint8_t x : d) printf("%02x", x);
      printf(" %08x\n", (unsigned)MOD_REPLY[REQ[r].mod]);
    }
  } else if (what == "decode") {
    std::string line, mod, f;
    while (std::getline(std::cin, line)) {
      std::istringstream in(line);
      in >> mod;
      int m = 0;
      while (mod != MODS[m]) m++;
      Reassembler ra;
      Values v;
      int r = -1;
      bool done = false;
      while (in >> f) {
        uint8_t d[8];
        for (int i = 0; i < 8; i++) d[i] = std::stoi(f.substr(2 * i, 2), nullptr, 16);
        if (d[0] & 0x80) r = Volvo::matchReply(m, d);
        done = ra.feed(d, 8);
      }
      if (!done || r < 0 || ra.len < REQ[r].need) { puts("none {}"); continue; }
      Volvo::decode(r, ra.buf, v, 1);
      char j[2560];
      Volvo::json(v, 1, true, j, sizeof j);
      printf("%s %s\n", REQ_ID[r], j);
    }
  } else {
    return logic();
  }
}
