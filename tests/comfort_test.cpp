// g++ -std=c++20 -Wall -Wextra -o /tmp/t2 tests/comfort_test.cpp && /tmp/t2
#include "../packages/comfort.h"
#include <cstdio>
#include <cstdlib>
void ok(bool c, const char *n) { if (!c) { printf("FAILED: %s\n", n); exit(1); } }
int main() {
  using namespace comfort;
  ok(fabsf(dew_point(20, 50) - 9.3f) < .1f && fabsf(dew_point(25, 60) - 16.7f) < .1f && fabsf(dew_point(20, 100) - 20) < .01f, "dew point");
  for (int m = 1; m <= 12; m++) { auto i = ideal(m, false); ok(i.day_min < i.day_max && i.night_min >= 18 && i.hum_min < i.hum_max, "ranges"); }
  ok(std::string(ideal(1, false).season) == "winter" && std::string(ideal(1, true).season) == "summer" && std::string(ideal(12, true).season) == "summer" && std::string(ideal(7, true).season) == "winter", "hemispheres");
  ok(verdict(22.04f, 50.4f, 12, 14, false) == "Ideal temperature, ideal humidity", "rounding");
  ok(verdict(20.4f, 60, 12, 14, false) == "Ideal temperature, slightly humid", "humid");
  puts("comfort: all good");
}
