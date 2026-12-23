// g++ -std=c++20 -Wall -Wextra -o /tmp/t3 tests/climate_timers_test.cpp && /tmp/t3
#include "../packages/climate_timers.h"
#include <cstdio>
using namespace climate_timers;
int failures = 0, checks = 0;
void ok(bool c, const char *n) { checks++; if (!c) { failures++; printf("FAILED: %s\n", n); } }
int main() {
  for (uint32_t start : {0u, 5000u, 4294967295u - 600000u})  // the last one: millis wraps during the timer
    for (int chosen : OFF_MINUTES) {
      int m = chosen; uint32_t f = 0; bool was = true; int expired = 0; uint32_t when = 0;
      for (uint32_t s = 0; s <= 9 * 3600; s += 2) {
        const auto e = step(m, f, was, start + s * 1000, expired == 0);
        if (e == EXPIRED) { expired++; when = s; was = false; }
        ok(e != CANCELLED, "does not cancel itself"); ok(m >= 0 && m <= chosen, "never more than the chosen time");
      }
      ok(expired == (chosen ? 1 : 0), "expires only once");
      if (chosen) ok(when >= chosen * 60u && when <= chosen * 60u + 4, "at the right time");
    }
  int m = 60; uint32_t f = 0; bool was = true;
  for (uint32_t s = 0; s <= 1200; s += 2) step(m, f, was, s * 1000, true);
  ok(m == 40, "after 20 minutes 40 are left");
  f = 0; was = false; step(m, f, was, 3000, false); step(m, f, was, 5000, true);
  ok(m == 40, "goes on after a restart");
  ok(step(m, f, was, 7000, false) == CANCELLED && m == 0, "switched off by hand: cancelled");
  ok(step(m, f, was, 9000, true) == NOTHING && m == 0, "on again: no timer");
  m = 30; f = 0; was = false; step(m, f, was, 1000, false); ok(m == 30, "set with the unit off: stays");
  ok(text("X", 0) == "No timer" && text("X", 30) == "X in 30 min" && text("X", 60) == "X in 1 h" && text("X", 85) == "X in 1 h 25 min", "texts");
  // At night: off in 1 hour, automation back on at the chosen time
  for (int chosen : ON_MINUTES) if (chosen > 60) {
    int ms = 60, ma = chosen; uint32_t fs = 0, fa = 0; bool es = false, ea = false, on = true; int off_at = -1, on_at = -1;
    for (int s = 0; s <= 13 * 3600; s += 2) {
      if (step(ms, fs, es, s * 1000u, on) == EXPIRED) { on = false; es = false; off_at = s / 60; }
      if (step(ma, fa, ea, s * 1000u, false) == EXPIRED) { on = true; on_at = s / 60; }
    }
    ok(off_at == 60 && on_at == chosen && on, "off and then on again");
  }
  printf("%d checks, %d failures\n", checks, failures); return failures != 0;
}
