#pragma once
#include "esphome/core/component.h"
#include "esphome/core/version.h"
#include "esphome/core/hal.h"
#include "esphome/components/microphone/microphone.h"
#include "esphome/components/speaker/speaker.h"
#include "probe.h"

namespace esphome::shs_acoustic {

class AcousticTest final : public Component {
 public:
  AcousticTest(microphone::Microphone *mic, speaker::Speaker *source) : mic_(mic), source_(source) {}
  float get_setup_priority() const override { return setup_priority::HARDWARE + 1.0f; }

  void setup() override {
    // Listen passively to the existing right-channel I2S stream. Never
    // start, unmute, stop, record or forward the microphone.
#if ESPHOME_VERSION_CODE >= VERSION_CODE(2026, 11, 0)
    mic_->add_data_callback([this](const microphone::AudioCapture &capture) {
      probe_.capture(capture.data.data(), capture.data.size(), valid_(capture.stream_info));
    });
#else
    mic_->add_data_callback([this](const std::vector<uint8_t> &data) {
      probe_.capture(data.data(), data.size(), valid_(mic_->get_audio_stream_info()));
    });
#endif
  }

  void arm() {
    probe_.arm();
    source_->set_audio_stream_info(audio::AudioStreamInfo(16, 1, 48000));
  }

  bool advance(bool allowed, bool faulty) {
    const bool audible = !mic_->get_mute_state() && !source_->get_mute_state() &&
                         source_->get_volume() > 0.001f && !source_->get_pause_state();
    return probe_.advance(*source_, allowed && audible, faulty, millis());
  }

  Probe::Result close() { return probe_.close(*source_); }

 private:
  static bool valid_(const audio::AudioStreamInfo &info) {
    return info.get_bits_per_sample() == 32 && info.get_channels() == 1 && info.get_sample_rate() == 16000;
  }
  microphone::Microphone *mic_;
  speaker::Speaker *source_;
  Probe probe_;
};

}  // namespace esphome::shs_acoustic
