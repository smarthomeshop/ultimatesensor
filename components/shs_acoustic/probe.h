#pragma once

#include <atomic>
#include "tones.h"

namespace esphome::shs_acoustic {

// The ESPHome loop owns playback, the mic task owns Detector. A generation
// number accompanies both directions so an old callback cannot pass a retry.
class Probe {
 public:
  enum Result { PENDING, SKIP, FAIL, PASS };

  void arm() {
    generation_ += 4;
    if (generation_ == 0) generation_ = 4;
    result_ = PENDING;
    started_ = finishing_ = false;
    chunk_ = offset_ = 0;
    request_.store(0);
  }

  void capture(const uint8_t *data, size_t size, bool format_ok) {
    const uint32_t req = request_.load();
    if (req == 0) return;
    const uint32_t gen = req & ~3U;
    if (gen != seen_) {
      seen_ = gen;
      detector_ = Detector{};
      rejected_ = false;
    }
    const auto state = format_ok && !rejected_ ? detector_.feed(data, size, req & 1) : Detector::REJECT;
    rejected_ = state == Detector::REJECT;
    response_.store(gen | static_cast<uint32_t>(state));
  }

  template<class Source> bool advance(Source &src, bool allowed, bool faulty, uint32_t now_ms) {
    if (result_ != PENDING) return true;
    if (faulty) return end_(src, FAIL);
    if (!allowed) return end_(src, SKIP);
    if (!request_.load()) {
      if (!src.is_stopped()) return end_(src, SKIP);
      request_.store(generation_);
      return false;
    }
    const auto status = response_.load();
    if ((status & ~3U) != generation_) return false;
    const auto result = static_cast<Detector::Result>(status & 3);
    if (result == Detector::REJECT) return end_(src, FAIL);
    if (!started_) {
      if (result != Detector::BASELINE) return false;
      started_ = true;
      src.start();
      return false;
    }
    if (finishing_) {
      if (src.is_stopped() && result == Detector::MATCH) return end_(src, PASS);
      return false;
    }
    if (!src.is_running()) return false;
    // Nonblocking writes, at most 40 ms per loop. Retry short writes
    // without advancing the waveform past the accepted samples.
    for (unsigned n = 0; n < 4; ++n) {
      // Bound the look-ahead even when the shared DAC has a large buffer.
      // A late mute or a new conversation must not queue the second tone.
      if (chunk_ && chunk_ * 10U >= (now_ms - first_write_ms_) + 60U) break;
      if (offset_ == 0) render(chunk_, samples_);
      constexpr size_t bytes = sizeof(samples_);
      const size_t written = src.play(reinterpret_cast<const uint8_t *>(samples_) + offset_, bytes - offset_, 0);
      if (written > bytes - offset_ || written % 2) return end_(src, FAIL);
      if (written && !chunk_ && !offset_) {
        first_write_ms_ = now_ms;
        request_.store(generation_ | 1);
      }
      offset_ += written;
      if (offset_ != bytes) break;
      offset_ = 0;
      if (++chunk_ == CHUNKS) {
        src.finish();
        finishing_ = true;
        break;
      }
    }
    return false;
  }

  template<class Source> Result close(Source &src) {
    if (result_ == PENDING) end_(src, FAIL);
    return result_;
  }

 private:
  template<class Source> bool end_(Source &src, Result result) {
    request_.store(0);
    if (started_ && result != PASS) src.stop();
    result_ = result;
    return true;
  }
  std::atomic<uint32_t> request_{0}, response_{0};
  uint32_t generation_{0}, seen_{0}, first_write_ms_{0};
  Detector detector_;
  Result result_{SKIP};
  unsigned chunk_{0};
  size_t offset_{0};
  bool started_{false}, finishing_{false}, rejected_{false};
  int16_t samples_[CHUNK]{};  // outgoing synthetic tone only
};

}  // namespace esphome::shs_acoustic
