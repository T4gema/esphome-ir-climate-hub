#pragma once

#include <nvs.h>

#include <string>
#include <vector>

#include "esphome/components/remote_base/remote_base.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

namespace esphome::ir_remotes {

// Web requests run in the HTTP server task; IR receive and transmit run in the main loop.
// Everything shared between the two is protected by mutex_.
class IrRemotes : public Component, public AsyncWebHandler, public remote_base::RemoteReceiverListener {
 public:
  void set_base(web_server_base::WebServerBase *base) { this->base_ = base; }
  void set_page(const uint8_t *data, size_t len) {
    this->page_ = data;
    this->page_len_ = len;
  }
  void set_transmitter(remote_base::RemoteTransmitterBase *t) { this->tx_ = t; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  // Before web_server, so that "/" opens the tabbed page
  float get_setup_priority() const override { return setup_priority::WIFI - 0.5f; }

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) override;

  bool on_receive(remote_base::RemoteReceiveData data) override;

 protected:
  enum class State : uint8_t { IDLE, WAITING, CAPTURED, TIMEOUT };
  struct Job {
    std::vector<int16_t> code;
    uint8_t times;
  };

  void save_index_(AsyncWebServerRequest *request);
  bool enqueue_(std::vector<int16_t> code, AsyncWebServerRequest *request);
  bool read_code_(uint32_t id, std::vector<int16_t> &code);

  web_server_base::WebServerBase *base_{nullptr};
  remote_base::RemoteTransmitterBase *tx_{nullptr};
  const uint8_t *page_{nullptr};
  size_t page_len_{0};
  nvs_handle_t nvs_{0};

  Mutex mutex_;
  State state_{State::IDLE};
  uint32_t start_{0};
  std::vector<int16_t> captured_;
  std::vector<Job> queue_;

  // Only used by the HTTP task
  std::string body_;
  bool body_valid_{false};
};

}  // namespace esphome::ir_remotes
