#pragma once
// Decisions of the climate automation, free of any ESPHome code so that they can be tested on a PC
// (tests/climate_automation_test.cpp). Temperature comes before humidity.
#include <cmath>
#include <cstdio>
#include <string>

namespace automation_logic {

enum Mode { OFF, HEAT, COOL, DRY, OTHER };

struct Input {
  bool temp_enabled, humidity_enabled;  // the two switches
  bool cool;                            // false: heat, true: cool
  float t, u;                           // measured temperature and humidity
  float target, tolerance, max_humidity;
  Mode now;       // what the air conditioner is doing
  bool ours;      // the automation turned it on, in this mode
  int wait_min;   // minutes left before the next change is allowed
};

struct Decision {
  bool send{false};
  Mode mode{OFF};
  float setpoint{0};
  std::string status;
};

static constexpr float HUMIDITY_HYSTERESIS = 5.0f;  // dry down to 5 points below the maximum

inline std::string num(float v, int decimals) {
  char b[16];
  snprintf(b, sizeof(b), "%.*f", decimals, v);
  std::string s(b);
  if (s.size() > 2 && s.substr(s.size() - 2) == ".0")
    s.erase(s.size() - 2);
  return s;
}

inline Decision decide(const Input &d) {
  Decision s;
  if (!d.temp_enabled && !d.humidity_enabled) {
    s.status = "Disabled";
    return s;
  }
  const Mode temp_mode = d.cool ? COOL : HEAT;
  const std::string degrees = num(d.t, 1) + "°", humidity = num(d.u, 0) + "%";

  // A unit turned on by hand in a mode we do not manage is left alone
  const bool managed = d.ours || (d.now == temp_mode && d.temp_enabled) || (d.now == DRY && d.humidity_enabled);
  if (d.now != OFF && !managed) {
    s.status = "Unit turned on by hand in another mode: not touching it";
    return s;
  }

  // Temperature: starts beyond the tolerance, stops at the target
  const float threshold = d.now == temp_mode ? d.target : d.target + (d.cool ? d.tolerance : -d.tolerance);
  const bool needs_temp = d.temp_enabled && (d.cool ? d.t > threshold : d.t < threshold);

  // Humidity: drying cools the room, so never below target - tolerance
  const float lowest = d.target - d.tolerance;
  const bool humid =
      d.humidity_enabled && (d.now == DRY ? d.u > d.max_humidity - HUMIDITY_HYSTERESIS : d.u > d.max_humidity);
  const bool warm_enough = d.now == DRY ? d.t >= lowest : d.t >= lowest + 0.5f;

  const Mode wanted = needs_temp ? temp_mode : (humid && warm_enough ? DRY : OFF);

  if (wanted != d.now && d.wait_min > 0) {
    const char *what = wanted == OFF ? "switching off" : wanted == DRY ? "drying" : d.cool ? "cooling" : "heating";
    s.status = std::string("Minimum pause: ") + num(d.wait_min, 0) + " min before " + what;
    return s;
  }
  if (wanted != d.now) {
    s.send = true;
    s.mode = wanted;
    // One degree past the target: the unit measures near the ceiling and would stop too early
    s.setpoint = wanted == DRY ? floorf(lowest) : d.target + (d.cool ? -1.0f : 1.0f);
  }
  switch (wanted) {
    case HEAT:
      s.status = "Heating: " + degrees + ", target " + num(d.target, 1) + "°";
      break;
    case COOL:
      s.status = "Cooling: " + degrees + ", target " + num(d.target, 1) + "°";
      break;
    case DRY:
      s.status = "Drying: " + humidity + ", down to " + num(d.max_humidity - HUMIDITY_HYSTERESIS, 0) + "%";
      break;
    default:
      if (humid)
        s.status = "Humid (" + humidity + "), but no drying below " + num(lowest + 0.5f, 1) + "°: now " + degrees;
      else
        s.status = "All good: " + (d.temp_enabled ? degrees : std::string()) +
                   (d.temp_enabled && d.humidity_enabled ? ", " : "") + (d.humidity_enabled ? humidity : std::string());
  }
  return s;
}

}  // namespace automation_logic
