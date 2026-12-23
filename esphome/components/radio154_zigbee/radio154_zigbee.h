#pragma once

#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"

#include <array>
#include <cstdint>

namespace esphome {
namespace radio154_zigbee {

// ESPHome wrapper around the upstream Radio154 + ZigDevice stack.
//
// The upstream operations are synchronous and blocking (join can take
// tens of seconds, poll/report use experimental 320 MHz windows), so this
// component drives them from ESPHome intervals and keeps loop() empty.
// Wi-Fi, API and OTA must not be configured: the single ESP8266 radio is
// owned by the 802.15.4 stack while this component is active.
class Radio154ZigbeeComponent : public Component {
 public:
  void setup() override;
  void loop() override {}
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  void set_temperature_sensor(sensor::Sensor *sensor) { this->temperature_sensor_ = sensor; }
  void set_humidity_sensor(sensor::Sensor *sensor) { this->humidity_sensor_ = sensor; }
  void set_poll_interval(uint32_t ms) { this->poll_interval_ms_ = ms; }
  void set_report_interval(uint32_t ms) { this->report_interval_ms_ = ms; }
  void set_join_target(uint8_t channel, uint16_t pan_id, const std::array<uint8_t, 8> &extended_pan_id) {
    this->channel_ = channel;
    this->pan_id_ = pan_id;
    this->extended_pan_id_ = extended_pan_id;
    this->has_join_target_ = true;
  }
  void set_auto_join(bool auto_join) { this->auto_join_ = auto_join; }

  // Actions, e.g. from a physical button or a template button.
  bool join();
  bool forget();
  bool report_now();

 protected:
  void poll_();
  void apply_readings_();
  bool joined_();

  sensor::Sensor *temperature_sensor_{nullptr};
  sensor::Sensor *humidity_sensor_{nullptr};
  uint32_t poll_interval_ms_{1000};
  uint32_t report_interval_ms_{60000};

  uint8_t channel_{11};
  uint16_t pan_id_{0};
  std::array<uint8_t, 8> extended_pan_id_{};
  bool has_join_target_{false};
  bool auto_join_{false};

  float temperature_c_{22.5f};
  float humidity_pct_{48.0f};
  bool has_temperature_{false};
  bool has_humidity_{false};
};

}  // namespace radio154_zigbee
}  // namespace esphome
