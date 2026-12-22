// g++ -std=c++20 -Wall -Wextra -o /tmp/t1 tests/climate_automation_test.cpp && /tmp/t1
#include "../packages/climate_automation.h"
#include <algorithm>
using namespace automation_logic;
int failures = 0, checks = 0;
void ok(bool c, const char *n) { checks++; if (!c) { failures++; printf("FAILED: %s\n", n); } }
Input base() { return {true, true, false, 22.5f, 50, 23, 1, 58, OFF, false, 0}; }
bool sends(Input d, Mode m) { auto s = decide(d); return s.send && s.mode == m; }
bool idle(Input d) { return !decide(d).send; }

// A rough room, minute by minute for a day: checks the pause and the temperature band
void simulate(const char *name, bool cool, float outside, float natural_hum, bool temp, bool hum, float t) {
  float u = natural_hum, tmin = 99, tmax = 0; Mode now = OFF; int last = -999, changes = 0, shortest = 999;
  for (int m = 0; m < 24 * 60; m++) {
    auto s = decide({temp, hum, cool, t, u, cool ? 25.f : 23.f, 1, 58, now, now != OFF, std::max(0, 10 - (m - last))});
    if (s.send) { shortest = std::min(shortest, m - last); last = m; now = s.mode; changes++; }
    t += (outside - t) * 0.002f + (now == HEAT ? 0.08f : now == COOL ? -0.08f : now == DRY ? -0.03f : 0);
    u += (natural_hum - u) * 0.01f + (now == DRY ? -0.3f : now == COOL ? -0.1f : 0);
    if (m > 240) { tmin = std::min(tmin, t); tmax = std::max(tmax, t); }
  }
  printf("%-30s %.1f-%.1f C, %d changes in 24 h, shortest pause %d min\n", name, tmin, tmax, changes, shortest);
  ok(shortest >= 10, "minimum pause in the simulation");
  if (temp && !cool) ok(tmin > 21.2f && tmax < 24.2f, "temperature out of band while heating");
}

int main() {
  auto d = base(); ok(idle(d), "nothing to do");
  d = base(); d.t = 19.3f; d.u = 62; ok(sends(d, HEAT) && decide(d).setpoint == 24, "cold and humid: heats first");
  d.now = HEAT; d.ours = true; d.t = 22.9f; ok(idle(d), "heats up to the target");
  d.t = 23; ok(sends(d, DRY), "target reached but humid: dries");
  d.u = 50; ok(sends(d, OFF), "target reached and dry: off");
  d = base(); d.u = 62; d.now = DRY; d.ours = true; d.t = 21.9f; ok(sends(d, HEAT), "drying cooled the room: heats again");
  d.temp_enabled = false; ok(sends(d, OFF), "humidity only, room too cold: off");
  d.now = OFF; d.ours = false; d.t = 19.3f; ok(idle(d), "humidity only, cold room: does not start");
  d = base(); d.now = DRY; d.ours = true; d.u = 54; ok(idle(d), "dries down to 53"); d.u = 53; ok(sends(d, OFF), "stops at 53");
  d = base(); d.humidity_enabled = false; d.u = 75; ok(idle(d), "temperature only: ignores humidity");
  d = base(); d.cool = true; d.t = 24.1f; ok(sends(d, COOL) && decide(d).setpoint == 22, "cools");
  d.now = COOL; d.ours = true; d.t = 23; ok(sends(d, OFF), "cooled: off");
  d = base(); d.now = HEAT; d.ours = true; d.cool = true; ok(sends(d, OFF), "season changed: stops its own heating");
  d.ours = false; ok(idle(d), "heating turned on by hand: not touched");
  d = base(); d.now = OTHER; d.t = 15; ok(idle(d), "fan only by hand: not touched");
  d = base(); d.t = 15; d.wait_min = 3; ok(idle(d), "respects the pause");
  d.temp_enabled = d.humidity_enabled = false; d.wait_min = 0; ok(idle(d) && decide(d).status == "Disabled", "disabled");
  // Every combination: rules that must never break
  for (int k = 0; k < 8; k++) for (int o = 0; o < 5; o++) for (int n = 0; n < 2; n++) for (int a = 0; a < 2; a++)
    for (float t = 14; t < 33; t += .5f) for (float u = 30; u < 90; u += 4) for (float g = 17; g <= 29; g += .5f) for (float w = .5f; w <= 3; w += .5f) {
      Input x{bool(k & 1), bool(k & 2), bool(k & 4), t, u, g, w, 58, Mode(o), o && n, a * 5}; auto s = decide(x); checks++;
      if (s.status.empty() || (s.send && (a || !(k & 3) || s.mode == x.now || (s.mode == DRY && t < g - w) || (s.mode == HEAT && (x.cool || t >= g)) ||
          (s.mode == COOL && (!x.cool || t <= g)) || (s.mode != OFF && (s.setpoint < 14 || s.setpoint > 30))))) { ok(false, "general rule"); return 1; }
    }
  simulate("Winter, both", false, 10, 62, true, true, 19.3f);
  simulate("Winter, temperature only", false, 10, 62, true, false, 19.3f);
  simulate("Summer, both", true, 32, 70, true, true, 29);
  simulate("Mid-season, humidity only", false, 23.5f, 70, false, true, 23.5f);
  printf("%d checks, %d failures\n", checks, failures); return failures != 0;
}
