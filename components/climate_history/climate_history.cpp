#include "climate_history.h"

#include <cstring>
#include <memory>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::climate_history {

using namespace history_data;

static const char *const TAG = "climate_history";
static constexpr uint32_t SAVE_EVERY = 6;  // slots between two saves: 30 minutes

struct Saved {
  uint32_t version;
  uint32_t current;
  std::array<Point, N> points;
};
static constexpr uint32_t VERSION = 1;

void ClimateHistory::setup() {
  if (nvs_open("clim_history", NVS_READWRITE, &this->nvs_) == ESP_OK) {
    auto s = std::make_unique<Saved>();
    size_t len = sizeof(Saved);
    if (nvs_get_blob(this->nvs_, "points", s.get(), &len) == ESP_OK && len == sizeof(Saved) && s->version == VERSION) {
      this->data_.points = s->points;
      this->data_.current = s->current;
    }
  } else {
    this->nvs_ = 0;
    ESP_LOGE(TAG, "Storage not available: the history is lost on restart");
  }
  this->saved_slot_ = this->data_.current;
  this->start_ms_ = millis();
  this->temperature_->add_on_state_callback([this](float x) {
    LockGuard guard(this->mutex_);
    this->data_.t.add(x);
  });
  this->humidity_->add_on_state_callback([this](float x) {
    LockGuard guard(this->mutex_);
    this->data_.u.add(x);
  });
  this->set_interval(1000, [this]() { this->step_(); });
  this->base_->init();
  this->base_->add_handler(this);
}

void ClimateHistory::dump_config() {
  ESP_LOGCONFIG(TAG, "Climate history:\n  Saved points: %d of %d", N - this->data_.first(), N);
}

void ClimateHistory::step_() {
  const auto utc = this->clock_->utcnow();
  bool save = false;
  {
    LockGuard guard(this->mutex_);
    uint32_t slot;
    if (utc.is_valid()) {
      slot = (uint32_t) (utc.timestamp / PERIOD);
      this->start_ms_ = millis() - (uint32_t) (utc.timestamp % PERIOD) * 1000;
      if (!this->time_known_) {
        this->time_known_ = true;
        this->data_.clock(slot);
        this->saved_slot_ = slot;
      }
    } else {
      slot = this->data_.current;
      if (millis() - this->start_ms_ >= PERIOD * 1000) {
        slot++;
        this->start_ms_ += PERIOD * 1000;
      }
    }
    this->data_.step(slot);
    if (this->data_.current - this->saved_slot_ >= SAVE_EVERY) {
      this->saved_slot_ = this->data_.current;
      save = true;
    }
  }
  if (save)
    this->save_();
}

void ClimateHistory::save_() {
  if (this->nvs_ == 0)
    return;
  auto s = std::make_unique<Saved>();
  {
    LockGuard guard(this->mutex_);
    // One field at a time: a whole copy (8 KB) would not fit in the stack
    s->version = VERSION;
    s->current = this->data_.current;
    s->points = this->data_.points;
  }
  if (nvs_set_blob(this->nvs_, "points", s.get(), sizeof(Saved)) != ESP_OK || nvs_commit(this->nvs_) != ESP_OK)
    ESP_LOGW(TAG, "Could not save");
}

bool ClimateHistory::canHandle(AsyncWebServerRequest *request) const {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  return request->method() == HTTP_GET && std::string(request->url_to(buf).c_str()) == "/climate_history/data";
}

// Little endian: uint32 seconds since the last point, uint16 period, uint16 count, then the points (int16 t, int16 u)
// and at the end the average in progress, which stands for "now"
void ClimateHistory::handleRequest(AsyncWebServerRequest *request) {
  std::string body;
  {
    LockGuard guard(this->mutex_);
    const int first = this->data_.first();
    const uint16_t n = N - first, period = PERIOD;
    const uint32_t age = (millis() - this->start_ms_) / 1000;
    const Point now = this->data_.partial();
    body.reserve(8 + (n + 1) * sizeof(Point));
    body.append((const char *) &age, 4).append((const char *) &period, 2).append((const char *) &n, 2);
    body.append((const char *) (this->data_.points.data() + first), n * sizeof(Point));
    body.append((const char *) &now, sizeof(Point));
  }
  auto *r = request->beginResponse(200, "application/octet-stream", body);
  r->addHeader("Cache-Control", "no-store");
  request->send(r);
}

}  // namespace esphome::climate_history
