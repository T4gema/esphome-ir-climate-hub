// 5-minute averages of temperature and humidity for 7 days. No ESPHome in here: tests/climate_history_test.cpp
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace history_data {

static constexpr uint32_t PERIOD = 300;  // seconds
static constexpr int N = 7 * 24 * 12;
static constexpr int16_t EMPTY = INT16_MIN;

struct Point {
  int16_t t{EMPTY}, u{EMPTY};  // hundredths of a degree, tenths of a point
};

struct Mean {
  float sum{0};
  int n{0};
  void add(float x) {
    if (std::isfinite(x)) {
      sum += x;
      n++;
    }
  }
  int16_t value(float scale) const {
    return n ? (int16_t) std::lround(std::clamp(sum / n * scale, -32000.0f, 32000.0f)) : EMPTY;
  }
};

// Time is split into 5-minute slots. Points are in order: the last one is slot current - 1.
// Until the time arrives from the internet, slots go on from the saved ones; then clock() puts them right.
struct History {
  std::array<Point, N> points{};
  uint32_t current{0};
  int fresh{0};  // added since the board started
  Mean t, u;

  Point partial() const { return {t.value(100), u.value(10)}; }

  void step(uint32_t slot) {
    if (slot <= current) return;
    push_(partial());
    t = u = {};
    const uint32_t empty = std::min<uint32_t>(slot - current - 1, N);
    for (uint32_t i = 0; i < empty; i++) push_({});
    current = slot;
  }

  // First time the clock is known: the time spent switched off goes between the saved points and the new ones
  void clock(uint32_t slot) {
    if (slot > current) {
      const int old = N - fresh, shift = (int) std::min<uint32_t>(slot - current, old);
      std::copy(points.begin() + shift, points.begin() + old, points.begin());
      std::fill(points.begin() + old - shift, points.begin() + old, Point{});
    }
    current = slot;
  }

  int first() const {  // index of the first point with data, N if there is none
    int i = 0;
    while (i < N && points[i].t == EMPTY && points[i].u == EMPTY) i++;
    return i;
  }

 protected:
  void push_(Point p) {
    std::copy(points.begin() + 1, points.end(), points.begin());
    points[N - 1] = p;
    if (fresh < N) fresh++;
  }
};

}  // namespace history_data
