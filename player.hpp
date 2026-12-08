#pragma once
#include "raylib.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <vector>

class Player {
public:
  using Tap = void (*)(void *buffer, unsigned int frames);

  explicit Player(Tap tap = nullptr) : tap_(tap) { self_ = this; }
  ~Player() { unload(); }

  bool load(const char *path) {
    Wave w = LoadWave(path); // any raylib-supported format (mp3, wav, ...)
    if (!IsWaveValid(w))
      return false;
    WaveFormat(&w, w.sampleRate, 32, 2); // float stereo
    unload();
    auto *p = static_cast<float *>(w.data);
    samples_.assign(p, p + size_t(w.frameCount) * 2);
    rate_ = w.sampleRate;
    UnloadWave(w);
    cursor_ = 0;
    stream_ = LoadAudioStream(rate_, 32, 2);
    SetAudioStreamCallback(stream_, &Player::fill);
    PlayAudioStream(stream_);
    return true;
  }

  void seek(float sec) {
    size_t frame = size_t(std::max(sec, 0.0f) * rate_);
    cursor_ = std::min(frame * 2, samples_.size());
  }
  float time() const { return rate_ ? cursor_ / 2.0f / rate_ : 0; }
  bool playing() const { return IsAudioStreamPlaying(stream_); }
  void pause() { PauseAudioStream(stream_); }
  void resume() { ResumeAudioStream(stream_); }

private:
  void unload() {
    if (IsAudioStreamValid(stream_))
      UnloadAudioStream(stream_); // stops the callback before data is freed
    stream_ = {};
  }

  static void fill(void *buffer, unsigned int frames) {
    Player &p = *self_;
    auto *out = static_cast<float *>(buffer);
    size_t want = size_t(frames) * 2, c = p.cursor_;
    size_t n =
        c < p.samples_.size() ? std::min(want, p.samples_.size() - c) : 0;
    std::memcpy(out, p.samples_.data() + c, n * sizeof(float));
    std::memset(out + n, 0, (want - n) * sizeof(float));
    p.cursor_.compare_exchange_strong(c, c + n); // don't undo a concurrent seek
    if (p.tap_)
      p.tap_(buffer, frames);
  }

  inline static Player *self_ = nullptr; // raylib callbacks carry no user data
  Tap tap_;
  AudioStream stream_{};
  std::vector<float> samples_;
  unsigned int rate_ = 0;
  std::atomic<size_t> cursor_{0}; // in samples (frames * 2)
};
