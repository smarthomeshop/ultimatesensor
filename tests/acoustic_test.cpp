// Host-only simulation. The detector and nonblocking transport are the firmware code.
#include "probe.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>
#include <array>

using namespace esphome::shs_acoustic;

struct Input {
  bool active{false};
  bool finished{false};
  bool blocked{false};
  size_t used{0}, limit{CHUNK * 2};
  unsigned starts{0}, stops{0};
  std::array<int16_t, CHUNK * CHUNKS> sent{};
  bool is_stopped() const { return !active; }
  bool is_running() const { return active; }
  void start() { ++starts; active = true; }
  void finish() { finished = true; active = false; }
  void stop() { ++stops; active = false; }
  size_t play(const uint8_t *data, size_t count, int wait) {
    assert(active && !wait);
    if (blocked) return 0;
    count = std::min(count, limit);
    assert(used + count <= sizeof(sent));
    std::memcpy(reinterpret_cast<uint8_t *>(sent.data()) + used, data, count);
    used += count;
    return count;
  }
};

static constexpr int HZ = 16000;
static double sine(int n, int hz) { return std::sin(6.283185307179586 * hz * n / HZ); }

enum Case { GOOD, SILENCE, WRONG_ORDER, WRONG_FREQ, A_ONLY, B_ONLY, BOTH, NO_GAP, NOISE, BACKGROUND,
            TOO_QUIET, LOUD_ROOM, REPEATED, VERY_SHORT, NO_TAIL, TOO_LATE, CLIPPED, DC, NO_PCM,
            BAD_FORMAT, MUTED, INTERRUPTED, BLOCKED, FAULT, SHORT_WRITE, PRETEND_IDLE, TOO_LONG_GAP };

Probe::Result run(Probe &probe, Case scene, int lag = 317, double gain = 0.13) {
  Input src;
  if (scene == SHORT_WRITE) src.limit = 640;
  if (scene == BLOCKED) src.blocked = true;
  if (scene == PRETEND_IDLE) src.active = true;
  std::mt19937 rng(37);
  std::normal_distribution<double> noise(0, 1);
  probe.arm();
  int pos = 0;
  bool seen = false;
  for (int i = 0; i < 400; i++) {
    const bool allowed = scene != MUTED && !(scene == INTERRUPTED && seen && pos > 2200);
    if (probe.advance(src, allowed, scene == FAULT, 0xFFFFFE00U + 10U * i)) break;
    if (scene == NO_PCM) continue;
    if (scene == INTERRUPTED) assert(src.used < 34 * CHUNK * 2);
    if (src.used && !seen) { pos = -lag; seen = true; }
    // Uneven mic packets. Each iteration supplies ten milliseconds.
    int32_t pcm[160]{};
    for (int j = 0; j < 160; ++j) {
      const int sample = pos++;
      const int n = sample - 640;
      const bool a = n >= 0 && n < 2560;
      const bool b = n >= 4800 && n < 7360;
      double x = 2 * noise(rng);
      if (seen && sample >= 0 && size_t(sample * 3) < src.used / 2)
        x += gain * src.sent[sample * 3];
      if (scene == BACKGROUND) x += 310 * (sine(sample, 1050) + sine(sample, 1700));
      if (scene == LOUD_ROOM) x += 550 * noise(rng);
      if (scene == BAD_FORMAT || scene == DC) x = 370;
      if (scene == NOISE) x = 300 * noise(rng);
      if (seen) {
        switch (scene) {
          case SILENCE: x = 0; break;
          case WRONG_ORDER: x = 300 * (a ? sine(n, 1700) : b ? sine(n, 1050) : 0); break;
          case WRONG_FREQ: x = 300 * (a ? sine(n, 950) : b ? sine(n, 1800) : 0); break;
          case A_ONLY: if (b) x = 0; break;
          case B_ONLY: if (a) x = 0; break;
          case BOTH: x = a || b ? 200 * (sine(n, 1050) + sine(n, 1700)) : 0; break;
          case NO_GAP: x = n < 0 || n >= 5120 ? 0 : 300 * sine(n, n < 2560 ? 1050 : 1700); break;
          case TOO_QUIET: x *= 0.005; break;
          case REPEATED: if (b) x = 300 * sine(n, 1050); break;
          case VERY_SHORT: if (n > 900 && !b) x = 0; break;
          case NO_TAIL: if (n >= 7360) x = 300 * sine(n, 1700); break;
          case CLIPPED: if (a) x = 32700; break;
          case TOO_LONG_GAP: x = 300 * (a ? sine(n, 1050) : (n >= 7000 && n < 9560) ? sine(n, 1700) : 0); break;
          default: break;
        }
      }
      pcm[j] = static_cast<int32_t>(x * 65536.0);
    }
    probe.capture(reinterpret_cast<const uint8_t *>(pcm), 4 * 103, scene != BAD_FORMAT);
    probe.capture(reinterpret_cast<const uint8_t *>(pcm + 103), 4 * 57, true);
  }
  auto outcome = probe.close(src);
  if (scene == MUTED || scene == FAULT || scene == PRETEND_IDLE) assert(!src.starts && !src.stops && !src.used);
  if (scene == INTERRUPTED || scene == BLOCKED) assert(src.stops == 1);
  if (outcome == Probe::PASS) {
    assert(src.starts == 1 && src.finished && !src.stops && src.used == sizeof(src.sent));
    for (auto v : src.sent) assert(std::abs(int(v)) <= 2301);
    // Check the actual emitted frequencies without using the detector bins.
    int edges[2]{};
    for (unsigned i = 1; i < src.sent.size(); i++) {
      if (src.sent[i] > 0 && src.sent[i-1] <= 0) ++edges[i >= CHUNK*34];
      if (i < CHUNK*4 || (i >= CHUNK*20 && i < CHUNK*34) || i >= CHUNK*50) assert(!src.sent[i]);
    }
    assert(std::abs(edges[0] - 168) <= 1 && std::abs(edges[1] - 272) <= 1);
  }
  return outcome;
}

int main() {
  Probe probe;
  for (int i = GOOD; i <= TOO_LONG_GAP; i++) {
    auto c = static_cast<Case>(i);
    auto want = c == GOOD || c == SHORT_WRITE ? Probe::PASS :
                c == MUTED || c == INTERRUPTED || c == PRETEND_IDLE ? Probe::SKIP : Probe::FAIL;
    auto got = run(probe, c, c == TOO_LATE ? 7000 : 317);
    if (want != got) {
      std::fprintf(stderr, "case %d expected %d got %d\n", i, int(want), int(got));
      return 1;
    }
  }
  for (int lag = 0; lag < 3200; lag += 19)
    for (double gain : {0.016, 0.15, 0.5}) assert(run(probe, GOOD, lag, gain) == Probe::PASS);
  assert(run(probe, SILENCE) == Probe::FAIL);
  assert(run(probe, GOOD) == Probe::PASS);
  std::puts("27 cases, 507 phase/delay/gain combinations and fail-to-pass retry passed");
}
