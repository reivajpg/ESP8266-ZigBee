#include "radio154_zigbee.h"

#include "esphome/core/log.h"

// Upstream Radio154 sources, staged flat by __init__.py at codegen time.
// RADIO154_INTERNAL opts this TU into the staged upstream headers; see
// _stage_upstream_sources() for why they are hidden otherwise.
#define RADIO154_INTERNAL
#include "Radio154.h"
#include "ZigDevice.h"

#include <cmath>

namespace esphome {
namespace radio154_zigbee {

static const char *const TAG = "radio154_zigbee";

void Radio154ZigbeeComponent::setup() {
  ESP_LOGI(TAG, "Starting Radio154 (experimental 802.15.4 on ESP8266 Wi-Fi radio)");
  Radio154::begin();
  ZigDevice::begin();

  if (this->temperature_sensor_ != nullptr) {
    this->temperature_sensor_->add_on_state_callback([this](float value) {
      if (!std::isnan(value)) {
        this->temperature_c_ = value;
        this->has_temperature_ = true;
      }
    });
  }
  if (this->humidity_sensor_ != nullptr) {
    this->humidity_sensor_->add_on_state_callback([this](float value) {
      if (!std::isnan(value)) {
        this->humidity_pct_ = value;
        this->has_humidity_ = true;
      }
    });
  }

  const auto &status = ZigDevice::status();
  ESP_LOGI(TAG, "Stage: %s (%s), saved: %s", status.stage, status.reason,
           status.saved ? "yes" : "no");

  if (this->auto_join_ && !status.saved) {
    // Deferred so setup() finishes and the log is visible first. Joining
    // blocks for up to ~45 s in the upstream stack.
    this->set_timeout(2000, [this]() { this->join(); });
  }

  this->set_interval("poll", this->poll_interval_ms_, [this]() { this->poll_(); });
  this->set_interval("report", this->report_interval_ms_,
                     [this]() { this->report_now(); });
}

void Radio154ZigbeeComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "Radio154 Zigbee end device:");
  ESP_LOGCONFIG(TAG, "  Poll interval: %u ms", this->poll_interval_ms_);
  ESP_LOGCONFIG(TAG, "  Report interval: %u ms", this->report_interval_ms_);
  ESP_LOGCONFIG(TAG, "  Clock lab (320 MHz) available: %s",
                Radio154::boostAvailable() ? "yes" : "no");
  if (this->has_join_target_) {
    ESP_LOGCONFIG(TAG, "  Join target: channel %u, PAN 0x%04X", this->channel_,
                  this->pan_id_);
  }
}

bool Radio154ZigbeeComponent::joined_() { return ZigDevice::status().saved; }

void Radio154ZigbeeComponent::poll_() {
  if (!this->joined_())
    return;
  // Keeps the sleepy end device alive (4-minute child timeout) and
  // services coordinator interview/read requests.
  ZigDevice::poll();
}

void Radio154ZigbeeComponent::apply_readings_() {
  const int temp_centi = static_cast<int>(std::lround(this->temperature_c_ * 100.0f));
  const int hum_centi = static_cast<int>(std::lround(this->humidity_pct_ * 100.0f));
  if (!ZigDevice::setReadings(temp_centi, hum_centi)) {
    ESP_LOGW(TAG, "Readings out of range: %.2f C, %.2f %%", this->temperature_c_,
             this->humidity_pct_);
  }
}

bool Radio154ZigbeeComponent::report_now() {
  if (!this->joined_()) {
    ESP_LOGW(TAG, "Not joined; skipping report");
    return false;
  }
  this->apply_readings_();
  const bool ok = ZigDevice::reportReadings();
  ESP_LOGI(TAG, "Report %.2f C / %.2f %%: %s", this->temperature_c_,
           this->humidity_pct_, ok ? "sent" : ZigDevice::status().reason);
  return ok;
}

bool Radio154ZigbeeComponent::join() {
  if (!this->has_join_target_) {
    ESP_LOGW(TAG, "No join target configured (channel/pan_id/extended_pan_id)");
    return false;
  }
  ESP_LOGI(TAG, "Joining channel %u PAN 0x%04X (permit join must be open)...",
           this->channel_, this->pan_id_);
  const bool ok = ZigDevice::join(this->channel_, this->pan_id_,
                                  this->extended_pan_id_.data(), 0);
  const auto &status = ZigDevice::status();
  ESP_LOGI(TAG, "Join %s: stage=%s reason=%s address=0x%04X", ok ? "ok" : "failed",
           status.stage, status.reason, status.address);
  return ok;
}

bool Radio154ZigbeeComponent::forget() {
  const bool ok = ZigDevice::forget();
  ESP_LOGI(TAG, "Forget local association: %s", ok ? "ok" : "failed");
  return ok;
}

}  // namespace radio154_zigbee
}  // namespace esphome
