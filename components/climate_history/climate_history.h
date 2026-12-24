#pragma once

#include <nvs.h>

#include "data.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

namespace esphome::climate_history {

// Web requests come from the HTTP server task: data_ is guarded by mutex_.
class ClimateHistory : public Component, public AsyncWebHandler {
 public:
  void set_base(web_server_base::WebServerBase *base) { this->base_ = base; }
  void set_clock(time::RealTimeClock *c) { this->clock_ = c; }
  void set_temperature(sensor::Sensor *s) { this->temperature_ = s; }
  void set_humidity(sensor::Sensor *s) { this->humidity_ = s; }

  void setup() override;
  void dump_config() override;
  void on_shutdown() override { this->save_(); }
  float get_setup_priority() const override { return setup_priority::WIFI - 0.5f; }

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;

 protected:
  void step_();
  void save_();

  web_server_base::WebServerBase *base_{nullptr};
  time::RealTimeClock *clock_{nullptr};
  sensor::Sensor *temperature_{nullptr};
  sensor::Sensor *humidity_{nullptr};
  nvs_handle_t nvs_{0};
  Mutex mutex_;
  history_data::History data_;
  bool time_known_{false};
  uint32_t start_ms_{0};      // start of the current slot
  uint32_t saved_slot_{0};        // slot of the last save
};

}  // namespace esphome::climate_history
