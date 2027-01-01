#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace esphome::shs_acoustic {

// 48 kHz mono mixer input, 10 ms chunks. No audio asset or stored capture.
constexpr unsigned CHUNK = 480;
constexpr unsigned CHUNKS = 60;
constexpr unsigned FIRST_HZ = 1050, SECOND_HZ = 1700;
constexpr float TAU = 6.28318530718f;
constexpr float PEAK = 2300.0f;

inline void render(unsigned chunk, int16_t *out) {
  // 40 ms lead-in, 160 ms A, 140 ms gap, 160 ms B, 100 ms tail.
  const unsigned tone = chunk >= 34 ? 34 : 4;
  if (chunk < tone || chunk >= tone + 16) {
    std::fill_n(out, CHUNK, 0);
    return;
  }
  const unsigned part = chunk - tone;
  const float omega = TAU * (tone == 4 ? FIRST_HZ : SECOND_HZ) / 48000.0f;
  const float cs = std::cos(omega), sn = std::sin(omega);
  // Both tones have an integer number of cycles every 20 ms.
  float y = 0, x = (tone == 4 && (part & 1)) ? -1.0f : 1.0f;
  for (unsigned i = 0; i < CHUNK; i++) {
    float gain = PEAK;
    if (part == 0) gain *= float(i) / CHUNK;
    if (part == 15) gain *= float(CHUNK - i) / CHUNK;
    out[i] = static_cast<int16_t>(gain * y);
    const float xn = x * cs - y * sn;
    y = y * cs + x * sn;
    x = xn;
  }
}

// Used on the microphone task only. Two Goertzel bins over 20 ms at 16 kHz.
// Only filter state, energy and timing counters survive a sample.
class Detector {
 public:
  enum Result { LISTENING, BASELINE, MATCH, REJECT };

  Result feed(const uint8_t *data, size_t size, bool emitted) {
    if (size % 4 != 0) return REJECT;
    if (emitted && !emitted_) {
      if (baseline_ < 16) return REJECT;
      emitted_ = true;
      clear_frame_();
    }
    for (size_t pos = 0; pos < size; pos += 4) {
      int32_t raw;
      std::memcpy(&raw, data + pos, sizeof(raw));
      // I2S gives one left-aligned signed 32-bit sample per frame.
      const float v = float(raw) * (1.0f / 65536.0f);
      if (std::abs(v) >= 32000.0f) return REJECT;
      energy_ += v * v;
      a_.add(v);
      b_.add(v);
      if (++count_ == SAMPLES) {
        const bool ok = evaluate_frame_();
        clear_frame_();
        if (!ok) return REJECT;
      }
    }
    if (!emitted_) return baseline_ >= 16 ? BASELINE : LISTENING;
    return second_len_ >= 6 && silence_ >= 5 ? MATCH : LISTENING;
  }

 private:
  static constexpr unsigned SAMPLES = 320;
  struct Bin {
    explicit Bin(unsigned hz) : c(2.0f * std::cos(TAU * hz / 16000.0f)) {}
    void add(float x) {
      const float y = x + c * y1 - y2;
      y2 = y1;
      y1 = y;
    }
    float power() const { return (y1 * y1 + y2 * y2 - c * y1 * y2) * (2.0f / (SAMPLES * SAMPLES)); }
    float c, y1{0}, y2{0};
  };
  void clear_frame_() {
    a_.y1 = a_.y2 = b_.y1 = b_.y2 = energy_ = 0;
    count_ = 0;
  }
  bool evaluate_frame_() {
    const float a = a_.power(), b = b_.power(), total = energy_ / SAMPLES;
    if (!emitted_) {
      ++baseline_;
      background_sum_ += total;
      peak_a_ = std::max(a, peak_a_);
      peak_b_ = std::max(b, peak_b_);
      return true;
    }
    ++frame_;
    // At least 6 dB above ambient RMS, 12 dB above that bin's peak
    // background, 65% spectral purity and 12 dB over the other tone.
    const float floor = std::max(36.0f, 4.0f * background_sum_ / baseline_);
    const bool first = a > floor && a > 16 * peak_a_ && a > 0.65f * total && a > 16 * b;
    const bool second = b > floor && b > 16 * peak_b_ && b > 0.65f * total && b > 16 * a;
    const bool quiet = a < floor && b < floor && total < 2 * floor;
    if (first) {
      if (second_len_ || silence_ > 1 || ++first_len_ > 9) return false;
      if (first_len_ == 1) first_at_ = frame_;
      silence_ = 0;
      return first_at_ >= 2 && first_at_ <= 21;
    }
    if (second) {
      if (first_len_ < 6 || (second_len_ && silence_ > 1)) return false;
      if (!second_len_ && (silence_ < 4 || frame_ - first_at_ < 13 || frame_ - first_at_ > 17)) return false;
      silence_ = 0;
      return ++second_len_ <= 9;
    }
    if (quiet && first_len_) ++silence_;
    if (!first_len_ && frame_ > 21) return false;
    if (first_len_ && !second_len_ && frame_ - first_at_ > 17) return false;
    return !second_len_ || frame_ - first_at_ <= 36 || silence_ >= 5;
  }
  Bin a_{FIRST_HZ}, b_{SECOND_HZ};
  unsigned count_{0}, baseline_{0}, frame_{0}, first_at_{0}, first_len_{0}, second_len_{0}, silence_{0};
  float energy_{0}, background_sum_{0}, peak_a_{0}, peak_b_{0};
  bool emitted_{false};
};

}  // namespace esphome::shs_acoustic
