#pragma once
// Suggested ranges by season, and dew point. No ESPHome code here.
// Sources: winter 19-22 °C, 40-50 % and summer 24-26 °C are Italian Ministry of Health advice as reported by the
// press; sleep 18-21 °C comes from a 2020 study of 3.75 million nights. The other values are in-between choices.
// This is general advice, not medical advice: change the numbers to your taste.
#include <cmath>
#include <string>

namespace comfort {

struct Ideal {
  int day_min, day_max, night_min, night_max, hum_min, hum_max;
  const char *season;
};

inline Ideal ideal(int month, bool southern) {
  if (southern)
    month = (month + 5) % 12 + 1;
  if (month >= 11 || month <= 3)
    return {19, 22, 18, 21, 40, 50, "winter"};
  if (month >= 6 && month <= 9)
    return {24, 26, 23, 25, 40, 60, "summer"};
  return {20, 24, 18, 22, 40, 55, "mid-season"};
}

inline bool night(int hour) { return hour >= 22 || hour < 7; }

inline float dew_point(float t, float u) {
  const float g = logf(u / 100.0f) + 17.62f * t / (243.12f + t);
  return 243.12f * g / (17.62f - g);
}

inline std::string range(int a, int b, const char *unit) { return std::to_string(a) + "–" + std::to_string(b) + unit; }

inline std::string verdict(float t, float u, int month, int hour, bool southern) {
  const auto i = ideal(month, southern);
  const int a = night(hour) ? i.night_min : i.day_min, b = night(hour) ? i.night_max : i.day_max;
  // Judge the rounded values, as shown on the page
  const float tt = roundf(t * 10) / 10, uu = roundf(u);
  std::string s = tt < a - 2 ? "Cold" : tt < a ? "A bit cool" : tt > b + 2 ? "Hot" : tt > b ? "A bit warm" : "Ideal temperature";
  s += uu < i.hum_min - 10 ? ", very dry air" : uu < i.hum_min ? ", slightly dry air" : uu > i.hum_max + 10 ? ", very humid"
       : uu > i.hum_max ? ", slightly humid" : ", ideal humidity";
  return s;
}

}  // namespace comfort
