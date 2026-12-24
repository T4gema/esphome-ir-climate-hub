// g++ -std=c++20 -Wall -Wextra -o /tmp/t4 tests/climate_history_test.cpp && /tmp/t4
#include "../components/climate_history/data.h"
#include <cstdio>
using namespace history_data;
int failures = 0, checks = 0;
void ok(bool c, const char *n) { checks++; if (!c) { failures++; printf("FAILED: %s\n", n); } }
// every point carries the number of its slot, so a misplaced one shows
void run(History &s, int slots) { for (int i = 0; i < slots; i++) { s.t.add((s.current % 300) / 1.0f); s.u.add(50); s.step(s.current + 1); } }
bool in_place(const History &s, int64_t offset = 0, int count = N) {
  for (int i = N - count; i < N; i++) if (s.points[i].t != EMPTY && s.points[i].t != (int16_t) (((int64_t) s.current - N + i - offset) % 300) * 100) return false;
  return true;
}
int filled(const History &s) { int n = 0; for (auto &p : s.points) n += p.t != EMPTY; return n; }
int main() {
  History s; ok(s.first() == N, "empty at first"); ok(s.partial().t == EMPTY, "no average");
  s.t.add(20); s.t.add(21); s.t.add(NAN); s.u.add(55.5f); ok(s.partial().t == 2050 && s.partial().u == 555, "average, ignores missing readings");
  s = {}; s.clock(6000000); run(s, 10); ok(filled(s) == 10 && s.first() == N - 10 && in_place(s), "ten points");
  s.step(s.current + 4); run(s, 5); ok(filled(s) == 15 && in_place(s), "gap without readings");
  run(s, 3 * N); ok(filled(s) == N && in_place(s), "full, the oldest leave");
  for (int off_for : {0, 1, 12, 500, N, 3 * N}) for (int before_clock : {0, 1, 7}) {
    History b; b.points = s.points; b.current = s.current;  // restart
    run(b, before_clock);                                // no clock yet
    b.clock(s.current + off_for + before_clock);
    ok(filled(b) == std::max(0, N - before_clock - off_for) + before_clock, "restart: number of points");
    bool good = true;
    for (int i = 0; i < N - before_clock; i++) if (b.points[i].t != EMPTY) good &= b.points[i].t == (int16_t) (((int64_t) b.current - N + i) % 300) * 100;
    ok(good, "restart: old points keep their time");
    ok(in_place(b, off_for, before_clock), "restart: new points are the last"); run(b, 20); ok(b.points[N - 1].t != EMPTY, "then it goes on");
  }
  History c = s; c.clock(s.current - 1); ok(filled(c) == N, "clock slightly behind: nothing lost"); c.step(c.current - 5); ok(filled(c) == N, "past slot: ignored");
  History d = s; d.step(d.current + 100000); ok(filled(d) == 0, "off for a year: all empty");
  printf("%d checks, %d failures\n", checks, failures); return failures != 0;
}
