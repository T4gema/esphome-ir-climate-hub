#include "ir_remotes.h"

#include <algorithm>
#include <cstdlib>

#include "esphome/components/json/json_util.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::ir_remotes {

static const char *const TAG = "ir_remotes";

static constexpr uint32_t WAIT_MS = 20000;
static constexpr size_t MIN_PULSES = 12;    // below: noise or bare "repeat" codes
static constexpr size_t MAX_PULSES = 1024;
static constexpr size_t MAX_INDEX = 16384;
static constexpr size_t MAX_QUEUE = 5;
static constexpr uint32_t GAP_US = 40000;  // between two repeats of the same code

static void make_key(uint32_t id, char *buf, size_t len) { snprintf(buf, len, "k%u", (unsigned) id); }

static void reply(AsyncWebServerRequest *request, int code, const std::string &json) {
  auto *r = request->beginResponse(code, "application/json", json);
  r->addHeader("Cache-Control", "no-store");
  request->send(r);
}
static void error(AsyncWebServerRequest *request, int code, const char *text) {
  reply(request, code, std::string("{\"error\":\"") + text + "\"}");
}

void IrRemotes::setup() {
  const esp_err_t err = nvs_open("ir_remotes", NVS_READWRITE, &this->nvs_);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Storage unavailable: %s", esp_err_to_name(err));
    this->mark_failed();
    return;
  }
  this->base_->init();
  this->base_->add_handler(this);
}

void IrRemotes::dump_config() {
  ESP_LOGCONFIG(TAG, "IR remotes:\n  Page: %u bytes", (unsigned) this->page_len_);
}

void IrRemotes::loop() {
  Job job;
  {
    LockGuard guard(this->mutex_);
    if (this->state_ == State::WAITING && millis() - this->start_ > WAIT_MS)
      this->state_ = State::TIMEOUT;
    if (this->queue_.empty())
      return;
    job = std::move(this->queue_.front());
    this->queue_.erase(this->queue_.begin());
  }
  auto call = this->tx_->transmit();
  auto *tx_data = call.get_data();
  tx_data->reset();
  tx_data->set_carrier_frequency(38000);
  tx_data->set_data(remote_base::RawTimings(job.code.begin(), job.code.end()));
  call.set_send_times(job.times);
  call.set_send_wait(GAP_US);
  call.perform();
}

bool IrRemotes::on_receive(remote_base::RemoteReceiveData data) {
  LockGuard guard(this->mutex_);
  if (this->state_ != State::WAITING)
    return false;
  const auto &raw = data.get_raw_data();
  if (raw.size() < MIN_PULSES || raw.size() > MAX_PULSES)
    return false;
  this->captured_.clear();
  this->captured_.reserve(raw.size());
  for (int32_t v : raw)
    this->captured_.push_back((int16_t) std::clamp<int32_t>(v, -32000, 32000));
  // A code must end with a pulse: drop the trailing gap
  while (!this->captured_.empty() && this->captured_.back() < 0)
    this->captured_.pop_back();
  this->state_ = State::CAPTURED;
  ESP_LOGI(TAG, "Code learned: %u pulses", (unsigned) this->captured_.size());
  return false;
}

bool IrRemotes::canHandle(AsyncWebServerRequest *request) const {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  const std::string url(request->url_to(buf).c_str());
  // "/?panel" is still the original ESPHome page, shown in the first tab
  if (url == "/")
    return request->method() == HTTP_GET && !request->hasArg("panel");
  return url.rfind("/ir_remotes/", 0) == 0;
}

void IrRemotes::handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
  if (index == 0) {
    this->body_.clear();
    this->body_valid_ = total <= MAX_INDEX;
  }
  if (this->body_valid_)
    this->body_.append(reinterpret_cast<const char *>(data), len);
}

bool IrRemotes::read_code_(uint32_t id, std::vector<int16_t> &code) {
  char k[16];
  make_key(id, k, sizeof(k));
  size_t len = 0;
  if (nvs_get_blob(this->nvs_, k, nullptr, &len) != ESP_OK || len == 0 || len > MAX_PULSES * 2)
    return false;
  code.resize(len / 2);
  return nvs_get_blob(this->nvs_, k, code.data(), &len) == ESP_OK;
}

bool IrRemotes::enqueue_(std::vector<int16_t> code, AsyncWebServerRequest *request) {
  const int times = std::clamp(atoi(request->arg("times").c_str()), 1, 5);
  LockGuard guard(this->mutex_);
  if (this->queue_.size() >= MAX_QUEUE)
    return false;
  this->queue_.push_back({std::move(code), (uint8_t) times});
  return true;
}

void IrRemotes::save_index_(AsyncWebServerRequest *request) {
  std::string body = std::move(this->body_);
  this->body_.clear();
  if (!this->body_valid_ || body.empty()) {
    error(request, 400, "Missing data or too long");
    return;
  }
  this->body_valid_ = false;
  // "rev" stops two open browser tabs from overwriting each other
  uint32_t rev = 0;
  nvs_get_u32(this->nvs_, "rev", &rev);
  if (request->arg("rev") != std::to_string(rev)) {
    error(request, 409, "List changed elsewhere: reload the page");
    return;
  }
  if (!json::parse_json(body, [](JsonObject o) -> bool { return o["d"].is<JsonArray>(); })) {
    error(request, 400, "Invalid data");
    return;
  }
  rev++;
  if (nvs_set_blob(this->nvs_, "index", body.data(), body.size()) != ESP_OK ||
      nvs_set_u32(this->nvs_, "rev", rev) != ESP_OK || nvs_commit(this->nvs_) != ESP_OK) {
    error(request, 507, "Storage full");
    return;
  }
  reply(request, 200, "{\"rev\":" + std::to_string(rev) + "}");
}

void IrRemotes::handleRequest(AsyncWebServerRequest *request) {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  const std::string url(request->url_to(buf).c_str());

  if (url == "/") {
    auto *r = request->beginResponse(200, "text/html; charset=utf-8", this->page_, this->page_len_);
    r->addHeader("Content-Encoding", "gzip");
    r->addHeader("Cache-Control", "no-cache");
    request->send(r);
    return;
  }

  const std::string action = url.substr(sizeof("/ir_remotes/") - 1);

  if (request->method() == HTTP_GET) {
    if (action == "data") {
      uint32_t rev = 0;
      nvs_get_u32(this->nvs_, "rev", &rev);
      size_t len = 0;
      std::string index = "{\"d\":[]}";
      if (nvs_get_blob(this->nvs_, "index", nullptr, &len) == ESP_OK && len > 0 && len <= MAX_INDEX) {
        index.resize(len);
        if (nvs_get_blob(this->nvs_, "index", index.data(), &len) != ESP_OK) {
          error(request, 500, "Read failed");
          return;
        }
      }
      reply(request, 200, "{\"rev\":" + std::to_string(rev) + ",\"index\":" + index + "}");
    } else if (action == "status") {
      static const char *const NAMES[] = {"idle", "waiting", "captured", "timeout"};
      LockGuard guard(this->mutex_);
      reply(request, 200,
               std::string("{\"status\":\"") + NAMES[(uint8_t) this->state_] +
                   "\",\"pulses\":" + std::to_string(this->captured_.size()) + "}");
    } else {
      error(request, 404, "Not found");
    }
    return;
  }
  if (request->method() != HTTP_POST) {
    error(request, 405, "Method not allowed");
    return;
  }

  if (action == "save") {
    this->save_index_(request);
  } else if (action == "learn") {
    LockGuard guard(this->mutex_);
    this->captured_.clear();
    this->start_ = millis();
    this->state_ = State::WAITING;
    reply(request, 200, "{}");
  } else if (action == "cancel") {
    LockGuard guard(this->mutex_);
    this->captured_.clear();
    this->state_ = State::IDLE;
    reply(request, 200, "{}");
  } else if (action == "test" || action == "store") {
    std::vector<int16_t> code;
    {
      LockGuard guard(this->mutex_);
      if (this->state_ == State::CAPTURED)
        code = this->captured_;
    }
    if (code.empty()) {
      error(request, 409, "No code to use");
      return;
    }
    if (action == "test") {
      if (this->enqueue_(std::move(code), request)) {
        reply(request, 200, "{}");
      } else {
        error(request, 429, "Too many sends at once");
      }
      return;
    }
    uint32_t id = 0;
    nvs_get_u32(this->nvs_, "next_id", &id);
    id++;
    char k[16];
    make_key(id, k, sizeof(k));
    if (nvs_set_u32(this->nvs_, "next_id", id) != ESP_OK ||
        nvs_set_blob(this->nvs_, k, code.data(), code.size() * 2) != ESP_OK || nvs_commit(this->nvs_) != ESP_OK) {
      error(request, 507, "Storage full");
      return;
    }
    {
      LockGuard guard(this->mutex_);
      this->captured_.clear();
      this->state_ = State::IDLE;
    }
    reply(request, 200, "{\"id\":" + std::to_string(id) + "}");
  } else if (action == "send") {
    std::vector<int16_t> code;
    if (!this->read_code_(strtoul(request->arg("id").c_str(), nullptr, 10), code)) {
      error(request, 404, "Code not found: learn the button again");
    } else if (!this->enqueue_(std::move(code), request)) {
      error(request, 429, "Too many sends at once");
    } else {
      reply(request, 200, "{}");
    }
  } else if (action == "delete") {
    char k[16];
    make_key(strtoul(request->arg("id").c_str(), nullptr, 10), k, sizeof(k));
    nvs_erase_key(this->nvs_, k);
    nvs_commit(this->nvs_);
    reply(request, 200, "{}");
  } else {
    error(request, 404, "Not found");
  }
}

}  // namespace esphome::ir_remotes
