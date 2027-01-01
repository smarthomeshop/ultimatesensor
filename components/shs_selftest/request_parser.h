#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace esphome::shs_selftest {
// Never interpret text inside an Improv frame (including a Wi-Fi credential)
// as a test request. No allocation, no echo of host data or stored credentials.
class RequestParser {
 public:
  template<class Start, class Forward>
  void feed(uint8_t b, uint32_t now, Start start, Forward forward) {
    if (mode_ != IDLE && uint32_t(now - last_ms_) > 1000) reset_();
    last_ms_ = now;
    if (mode_ == IDLE) {
      if (b == 'I') mode_ = FRAME;
      else if (b == 'S') mode_ = LINE;
      else return;
    }
    if (mode_ == DROP) {
      if (b == '\n') reset_();
      return;
    }
    if (mode_ == FRAME) {
      frame_[used_++] = b;
      if (used_ <= 6 && b != "IMPROV"[used_-1]) {
        reset_();
      } else if (used_ >= 10 && used_ == 10U + frame_[8]) {
        forward(frame_, used_);
        reset_();
      }
      return;
    }
    constexpr char prefix[] = "SHS_TEST/1 start ";
    constexpr size_t offset = sizeof(prefix)-1;
    if (b != '\n') {
      if (used_ >= offset+33) { mode_ = DROP; return; }
      frame_[used_++] = b;
      return;
    }
    size_t n = used_;
    reset_();
    if (n && frame_[n-1]=='\r') --n;
    if (n <= offset || n > offset+32 || std::memcmp(frame_, prefix, offset)) return;
    for (size_t i = offset; i < n; ++i) {
      const auto c=frame_[i];
      if (!(('a'<=c && c<='z') || ('A'<=c && c<='Z') ||
            ('0'<=c && c<='9') || c=='-' || c=='_')) return;
    }
    n -= offset;
    if (n == last_len_ && !std::memcmp(frame_+offset, token_, n)) return;
    last_len_ = n;
    std::memcpy(token_, frame_+offset, n);
    start();
  }
 private:
  enum Mode : uint8_t { IDLE, LINE, FRAME, DROP } mode_{IDLE};
  uint32_t last_ms_{0};
  uint8_t frame_[265]{}, token_[32]{};
  size_t used_{0}, last_len_{0};
  void reset_() { used_=0; mode_=IDLE; }
};
}  // namespace esphome::shs_selftest
