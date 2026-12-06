#pragma once

#include <cassert>
#include <complex>
#include <format>
#include <iostream>
#include <numbers>
#include <ostream>

template <size_t N> struct Str {
  std::array<char, N> data;
  constexpr Str(const char (&s)[N]) : data(std::to_array(s)) {}
};

template <Str tag> std::ostream &LOG() {
  return std::cerr << std::format("[{}] ", tag.data.data());
}
using buffer_t = float;
using c_t = std::complex<float>;

void handle_fft(const std::vector<buffer_t> &in, std::vector<float> &out,
                int channels, int ch, bool apply_hanns);