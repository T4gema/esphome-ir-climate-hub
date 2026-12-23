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
  float setpoint;            // temperature the unit is set to now
  int since_correction_min;  // minutes since it last changed
};

struct Decision {
  bool send{false};
  Mode mode{OFF};
  float setpoint{0};
  std::string status;
};

static constexpr float HUMIDITY_HYSTERESIS = 5.0f;  // dry down to 5 points below the maximum
static constexpr float OFF_PAST = 1.0f;             // degrees past the target before switching off
static constexpr float BAND = 0.5f;                 // half a degree either side of the target is fine
static constexpr int CORRECT_EVERY = 20;            // minutes between corrections: rooms react slowly

// Below "setpoint + 2" a Haier only dries on and off: keep it 4 degrees below the room
inline float dry_setpoint(float t) { return std::fmin(30.0f, std::fmax(16.0f, roundf(t) - 4.0f)); }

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

  // How far the room is past the target, in the direction the unit works (negative: not there yet)
  const float past = d.cool ? d.target - d.t : d.t - d.target;
  const bool in_temp = d.temp_enabled && d.now == temp_mode;
  // An inverter is more efficient idling than cycling: hold the target, switch off only OFF_PAST degrees beyond it
  const bool needs_temp = d.temp_enabled && (in_temp ? past <= -BAND : past < -d.tolerance);
  const bool hold = in_temp && past < OFF_PAST;

  // Humidity: drying cools the room, so never below target - tolerance
  const float lowest = d.target - d.tolerance;
  const bool humid =
      d.humidity_enabled && (d.now == DRY ? d.u > d.max_humidity - HUMIDITY_HYSTERESIS : d.u > d.max_humidity);
  const bool warm_enough = d.now == DRY ? d.t >= lowest : d.t >= lowest + 0.5f;

  const Mode wanted = needs_temp ? temp_mode : humid && warm_enough ? DRY : hold ? temp_mode : OFF;

  // The unit measures near the ceiling, with an unknown offset: start one degree past the target, then correct
  // one degree at a time until the room stays inside the band
  const float dir = d.cool ? -1.0f : 1.0f, centre = roundf(d.target), start = centre + dir;
  const float step = (d.setpoint - centre) * dir;  // how far past the target the unit is set

  // Setpoint corrections that keep the mode: allowed during the minimum pause too
  float corrected = d.setpoint;
  if (in_temp && d.since_correction_min >= CORRECT_EVERY && past >= BAND && step > -1)
    corrected = centre + dir * std::fmin(3.0f, step - 1);
  else if (in_temp && d.since_correction_min >= CORRECT_EVERY && past <= -BAND && step < 3)
    corrected = centre + dir * std::fmax(-1.0f, step + 1);
  else if (d.now == DRY && wanted == DRY && d.t - d.setpoint < 3.0f)
    corrected = std::fmin(d.setpoint, dry_setpoint(d.t));
  corrected = std::fmin(30.0f, std::fmax(16.0f, corrected));

  // If drying cools the room too much, stop at once instead of waiting for the pause
  const bool too_cold = d.now == DRY && d.ours && d.t < lowest;
  const bool waiting = wanted != d.now && d.wait_min > 0 && !too_cold;

  if (wanted != d.now && !waiting) {
    s.send = true;
    s.mode = wanted;
    s.setpoint = wanted == DRY ? dry_setpoint(d.t) : start;
  } else if (corrected != d.setpoint) {
    s.send = true;
    s.mode = d.now;
    s.setpoint = corrected;
  }
  if (waiting) {
    const char *what = wanted == OFF ? "switching off" : wanted == DRY ? "drying" : d.cool ? "cooling" : "heating";
    s.status = std::string("Minimum pause: ") + num(d.wait_min, 0) + " min before " + what;
    return s;
  }
  switch (wanted) {
    case HEAT:
    case COOL:
      if (past > -BAND)
        s.status = "Holding " + num(d.target, 1) + "°: now " + degrees;
      else
        s.status = std::string(d.cool ? "Cooling: " : "Heating: ") + degrees + ", target " + num(d.target, 1) + "°";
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
