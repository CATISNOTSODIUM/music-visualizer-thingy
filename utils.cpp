#include "utils.hpp"
#include <numbers>

void my_fft(std::vector<c_t> &a, int n) {
  if (n == 1)
    return; // identity
  std::vector<c_t> even;
  std::vector<c_t> odd;
  for (int i = 0; i < n; ++i) {
    if (i & 1)
      odd.push_back(a[i]);
    else
      even.push_back(a[i]);
  }
  my_fft(even, n / 2);
  my_fft(odd, n / 2);
  for (int i = 0; i < n / 2; ++i) {
    auto w = std::polar(1.0f, -2.0f * (float)std::numbers::pi * i / n);
    a[i] = even[i] + odd[i] * w;
    a[i + n / 2] = even[i] - odd[i] * w;
  }
}

void hann_window(std::vector<c_t> &buffer, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    buffer[i] = buffer[i] * 0.5f *
                (1.0f - (float)std::cos(2.0f * std::numbers::pi * i / (n - 1)));
  }
}

void handle_fft(const std::vector<buffer_t> &in, std::vector<float> &out,
                int channels, int ch, bool apply_hanns = false) {
  size_t frames = in.size() / channels;
  size_t sz = std::bit_ceil(frames); // pad with power of two
  std::vector<c_t> fft_buffer(sz, 0.0f);
  for (size_t i = 0; i < frames; ++i) {
    fft_buffer[i] = in[i * channels + ch]; // de-interleave
  }

  if (apply_hanns)
    hann_window(fft_buffer, sz);

  my_fft(fft_buffer, sz);
  out.assign(sz / 2, 0.0f); // drop mirrored upper half
  for (size_t i = 0; i < sz / 2; ++i) {
    out[i] = std::abs(fft_buffer[i]);
  }
}
