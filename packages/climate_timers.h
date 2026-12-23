// Countdown of the off and on timers. No ESPHome in here, so it is tested on a PC: tests/climate_timers_test.cpp
#pragma once
#include <cstdint>
#include <string>

namespace climate_timers {

// Same order as the menus in climate-timers.yaml
static constexpr int OFF_MINUTES[] = {0, 30, 60, 90, 120, 180, 240, 360, 480};
static constexpr int ON_MINUTES[] = {0, 30, 60, 120, 180, 240, 300, 360, 420, 480, 600, 720};

enum Result { NOTHING, EXPIRED, CANCELLED };

// minutes: how many are left (0 = no timer), saved: after a power cut it goes on from there
// end: moment in millis, 0 = to be worked out; was_on: unit or automation active at the previous step
// The on timer always passes on = false: only the menu cancels it
inline Result step(int &minutes, uint32_t &end, bool &was_on, uint32_t now, bool on) {
  const bool just_off = was_on && !on;
  was_on = on;
  if (minutes <= 0) {
    minutes = 0;
    end = 0;
    return NOTHING;
  }
  // Everything switched off by hand first: the timer must not lie in wait for the next time
  if (just_off) {
    minutes = 0;
    end = 0;
    return CANCELLED;
  }
  if (end == 0) {
    end = now + (uint32_t) minutes * 60000UL;
    if (end == 0) end--;  // 0 means "to be worked out"
  }
  const int32_t left = (int32_t) (end - now);  // also right when millis starts again from zero
  if (left <= 0) {
    minutes = 0;
    end = 0;
    return EXPIRED;
  }
  minutes = (left + 59999) / 60000;
  return NOTHING;
}

inline std::string text(const char *what, int minutes) {
  if (minutes <= 0) return "No timer";
  const int h = minutes / 60, m = minutes % 60;
  return std::string(what) + " in " + (h ? std::to_string(h) + " h" : std::string()) + (h && m ? " " : "") +
         (m ? std::to_string(m) + " min" : std::string());
}

}  // namespace climate_timers
