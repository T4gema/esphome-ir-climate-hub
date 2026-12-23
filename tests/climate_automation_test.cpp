// Tests of the automation decisions: chosen cases, every combination, and a simulated room.
// g++ -std=c++20 -Wall -Wextra -o /tmp/t1 tests/climate_automation_test.cpp && /tmp/t1
#include "../packages/climate_automation.h"
#include <algorithm>
using namespace automation_logic;
int failures = 0, checks = 0;
void ok(bool c, const char *n) { checks++; if (!c) { failures++; printf("FAILED: %s\n", n); } }
Input base() { return {true, true, false, 22.5f, 50, 23, 1, 58, OFF, false, 0, 24, 60}; }
bool sends(Input d, Mode m) { auto s = decide(d); return s.send && s.mode == m; }
bool sets(Input d, Mode m, float t) { return sends(d, m) && decide(d).setpoint == t; }
bool idle(Input d) { return !decide(d).send; }

// Inverter: power follows the missing degrees, as read by a unit measuring 'high' degrees above the room
void simulate(const char *name, bool cool, float outside, float natural_hum, bool ct, bool cu, float t0, float high) {
  const float goal = cool ? 25 : 23;
  float t = t0, u = natural_hum, set = 24, tmin = 99, tmax = 0; Mode now = OFF; int last = -999, set_at = 0, changes = 0, corrections = 0, shortest = 999;
  for (int m = 0; m < 24 * 60; m++) {
    auto s = decide({ct, cu, cool, t, u, goal, 1, 60, now, now != OFF, std::max(0, 30 - (m - last)), set, m - set_at});
    if (s.send && s.mode != OFF && set != s.setpoint) { set = s.setpoint; set_at = m; }
    if (s.send && s.mode == now) corrections++;
    if (s.send && s.mode != now) {
      if (!(now == DRY && t < goal - 1)) shortest = std::min(shortest, m - last);
      last = m; now = s.mode; changes++;
    }
    const float power = std::clamp((cool ? t + high - set : set - t - high) * 0.5f, 0.0f, 1.0f);
    t += (outside - t) * 0.002f + (now == HEAT ? 0.08f * power : now == COOL ? -0.08f * power : now == DRY ? -0.03f : 0);
    u += (natural_hum - u) * 0.01f + (now == DRY ? -0.3f : now == COOL ? -0.1f * power : 0);
    if (m > 240) { tmin = std::min(tmin, t); tmax = std::max(tmax, t); }
  }
  printf("%-30s unit reads +%.0f: %.1f-%.1f C, %2d changes and %2d corrections in 24 h, pause %d min\n", name, high, tmin, tmax, changes, corrections, shortest);
  ok(shortest >= 30, "minimum pause in the simulation"); ok(corrections < 40, "too many commands");
  if (ct && !cool) ok(tmin > 21.5f && tmax < 24.2f, "temperature out of band while heating");
  if (ct && cool) ok(tmin > 23.2f && tmax < 26.6f, "temperature out of band while cooling");
}

int main() {
  auto d = base(); ok(idle(d), "nothing to do");
  d = base(); d.t = 19.3f; d.u = 62; ok(sets(d, HEAT, 24), "cold and humid: heats first, set to 24");
  d.now = HEAT; d.ours = true; d.t = 22.4f; d.since_correction_min = 5; ok(idle(d), "heats up to the target"); d.since_correction_min = 60; ok(sets(d, HEAT, 25), "not getting there: one up");
  d.t = 23; ok(sends(d, DRY), "target reached but humid: dries");
  d.u = 50; ok(idle(d), "target reached: stays on"); d.t = 23.5f; ok(sets(d, HEAT, 23), "half a degree past: one down");
  d.since_correction_min = 5; ok(idle(d), "waits between corrections"); d.since_correction_min = 60; d.setpoint = 23; d.t = 22.7f; ok(idle(d), "slightly below: still nothing");
  d.t = 22.5f; ok(sets(d, HEAT, 24), "half a degree below: one up"); d.setpoint = 26; ok(idle(d), "never more than 3 degrees past the target"); d.setpoint = 22;
  d.t = 23.9f; ok(idle(d), "slightly past: not switched off"); d.t = 24; ok(sends(d, OFF), "one degree past: off");
  d.wait_min = 5; d.setpoint = 24; ok(sets(d, HEAT, 23), "corrects during the pause too");
  d = base(); d.now = HEAT; d.t = 21; d.setpoint = 26; ok(idle(d), "set higher by hand while heating: not touched");
  d = base(); d.u = 62; d.now = DRY; d.ours = true; d.setpoint = 18; d.t = 21.9f; ok(sends(d, HEAT), "drying cooled the room: heats again");
  d.wait_min = 20; ok(sends(d, HEAT), "too cold while drying: does not wait for the pause");
  d.ours = false; ok(idle(d), "drying turned on by hand: waits for the pause"); d.ours = true;
  d.temp_enabled = false; ok(sends(d, OFF), "humidity only, cold room: off at once");
  d.wait_min = 0; d.now = OFF; d.ours = false; d.t = 19.3f; ok(idle(d), "humidity only, cold room: does not start");
  d = base(); d.now = DRY; d.ours = true; d.setpoint = 18; d.u = 54; ok(idle(d), "dries down to 53"); d.u = 53; ok(sends(d, OFF), "stops at 53");
  d = base(); d.u = 62; ok(sets(d, DRY, 19), "starts 4 degrees below the room");
  d = base(); d.now = DRY; d.ours = true; d.u = 59; d.target = 20.5f; d.tolerance = 1.5f; d.t = 19.4f; d.setpoint = 21; ok(sets(d, DRY, 16), "real case: set to 21 in a 19.4 room, lowers it");
  d.wait_min = 5; ok(sends(d, DRY), "the correction does not wait for the pause"); d.setpoint = 16; d.t = 19; ok(idle(d), "does not repeat the command");
  d = base(); d.humidity_enabled = false; d.u = 75; ok(idle(d), "temperature only: ignores humidity");
  d = base(); d.cool = true; d.t = 24.1f; ok(sets(d, COOL, 22), "cools, set to 22");
  d.now = COOL; d.ours = true; d.setpoint = 22; d.t = 22.5f; ok(sets(d, COOL, 23), "cooled: stays on, set to 23"); d.t = 22; ok(sends(d, OFF), "one degree below: off");
  d = base(); d.now = HEAT; d.ours = true; d.cool = true; ok(sends(d, OFF), "season changed: stops its own heating");
  d.ours = false; ok(idle(d), "heating turned on by hand while set to Cool: not touched");
  d = base(); d.now = HEAT; d.ours = true; d.temp_enabled = false; ok(sends(d, OFF), "temperature automation disabled: stops its own heating");
  d = base(); d.now = OTHER; d.t = 15; ok(idle(d), "fan only by hand: not touched");
  d = base(); d.t = 15; d.wait_min = 3; ok(idle(d), "respects the pause");
  d.temp_enabled = d.humidity_enabled = false; d.wait_min = 0; ok(idle(d) && decide(d).status == "Disabled", "disabled");
  // Every combination: rules that must never break, and no command repeated
  for (int k = 0; k < 8; k++) for (int o = 0; o < 5; o++) for (int n = 0; n < 2; n++) for (int a = 0; a < 2; a++) for (float im : {16.f, 21.f, 26.f, 30.f})
    for (float t = 14; t < 34; t += .5f) for (float u = 30; u < 90; u += 6) for (float goal = 17; goal <= 29; goal += .5f) for (float to = .5f; to <= 3; to += .5f) {
      Input x{bool(k & 1), bool(k & 2), bool(k & 4), t, u, goal, to, 58, Mode(o), o && n, a * 5, im, 60}; auto s = decide(x); checks++;
      const bool change = s.send && s.mode != x.now, too_cold = x.now == DRY && x.ours && t < goal - to;
      bool bad = s.status.empty() || (s.send && !(k & 3)) || (change && a && !too_cold) || (change && s.mode == DRY && t < goal - to) ||
                  (change && s.mode == HEAT && (x.cool || t >= goal)) || (change && s.mode == COOL && (!x.cool || t <= goal)) ||
                  (s.send && s.mode != OFF && (s.setpoint < 16 || s.setpoint > 30));
      if (s.send && !change) { auto y = x; y.setpoint = s.setpoint; y.since_correction_min = 0; bad |= s.setpoint == x.setpoint || (decide(y).send && decide(y).mode == y.now); }
      if (bad) { printf("k%d o%d n%d a%d im%.0f t%.1f u%.0f goal%.1f to%.1f -> %d %.1f\n", k, o, n, a, im, t, u, goal, to, s.mode, s.setpoint); ok(false, "general rule"); return 1; }
    }
  for (float high : {0.f, 1.f, 2.f}) {
    simulate("Winter, both", false, 8, 62, true, true, 19.3f, high);
    simulate("Winter, temperature only", false, 8, 62, true, false, 19.3f, high);
    simulate("Summer, both", true, 32, 70, true, true, 29, high);
  }
  simulate("Mid-season, humidity only", false, 23.5f, 70, false, true, 23.5f, 0);
  d = base(); d.now = HEAT; d.ours = true; d.t = 23.2f; printf("  %s\n", decide(d).status.c_str());
  printf("%d checks, %d failures\n", checks, failures); return failures != 0;
}
