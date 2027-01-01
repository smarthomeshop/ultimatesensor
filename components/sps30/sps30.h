#pragma once

#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/sensirion_common/i2c_sensirion.h"

namespace esphome::sps30 {

/// This class implements support for the Sensirion SPS30 i2c/UART Particulate Matter
/// PM1.0, PM2.5, PM4, PM10 Air Quality sensors.
class SPS30Component final : public PollingComponent, public sensirion_common::SensirionI2CDevice {
  SUB_SENSOR(pm_1_0)
  SUB_SENSOR(pm_2_5)
  SUB_SENSOR(pm_4_0)
  SUB_SENSOR(pm_10_0)
  SUB_SENSOR(pmc_0_5)
  SUB_SENSOR(pmc_1_0)
  SUB_SENSOR(pmc_2_5)
  SUB_SENSOR(pmc_4_0)
  SUB_SENSOR(pmc_10_0)
  SUB_SENSOR(pm_size)

 public:
  void set_auto_cleaning_interval(uint32_t auto_cleaning_interval) { fan_interval_ = auto_cleaning_interval; }
  void set_idle_interval(uint32_t idle_interval) { idle_interval_ = idle_interval; }
  void setup() override;
  void update() override;
  void dump_config() override;

  bool start_fan_cleaning();
  bool stop_measurement();
  bool start_measurement();

  // Called exclusively on the main loop, from a user-requested self-test.
  void quick_test_begin() { quick_ = {}; }
  int quick_test_step();
  bool quick_test_known() const { return setup_complete_ && serial_number_[0] && raw_firmware_version_; }
  unsigned quick_test_samples() const { return quick_.count; }
  float quick_test_pm25() const { return quick_.pm25; }
  bool quick_test_has_status() const { return quick_.status_ok; }
  bool quick_test_measuring() const { return measuring_; }
  const char *quick_test_error() const { return quick_.error; }

 protected:
  struct Probe {
    uint32_t last_read{0};
    float pm25{0};
    const char *error{"No fresh PM frames"};
    unsigned count{0};
    bool primed{false};
    bool status_ok{false};
    int result{0};
  } quick_;
  bool read_pending_{false};
  bool measuring_{false};
  uint32_t started_ms_{0};

  bool setup_complete_{false};
  uint16_t raw_firmware_version_;
  char serial_number_[17] = {0};  /// Terminating NULL character
  uint8_t skipped_data_read_cycles_ = 0;
  uint32_t next_state_ms_ = 0;

  enum NextState : uint8_t { WAKE, READ, NONE } next_state_{NONE};

  bool start_continuous_measurement_();

  optional<uint32_t> fan_interval_;
  optional<uint32_t> idle_interval_;
};

}  // namespace esphome::sps30
