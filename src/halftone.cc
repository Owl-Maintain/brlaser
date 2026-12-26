// This file is part of the brlaser printer driver.
//
// Copyright 2026 brlaser contributors
//
// brlaser is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 2 of the License, or
// (at your option) any later version.
//
// brlaser is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with brlaser.  If not, see <http://www.gnu.org/licenses/>.

#include "halftone.h"
#include <algorithm>
#include <cmath>

namespace {

uint8_t clamp_u8(int v) {
  return static_cast<uint8_t>(std::max(0, std::min(255, v)));
}

int clamp_i(int v, int lo, int hi) {
  return std::max(lo, std::min(hi, v));
}

}  // namespace

halftone_options halftone_options::text_default() {
  halftone_options o = {halftone_mode::text_sharp, tuning::kTextSharpen,
                        tuning::kTextGamma, tuning::kTextThreshold};
  return o;
}

halftone_options halftone_options::graphics_default() {
  halftone_options o = {halftone_mode::graphics, 0.0, tuning::kGraphicsGamma, 128u};
  return o;
}

row_converter::row_converter(unsigned width_px, const halftone_options &options)
    : width_px_(width_px),
      options_(options),
      out_((static_cast<size_t>(width_px) + 7) / 8, 0),
      lut_(256, 0),
      cur_err_(static_cast<size_t>(width_px) + 2, 0),
      next_err_(static_cast<size_t>(width_px) + 2, 0),
      reverse_(false) {
  const double gamma = options_.gamma > 0.0 ? options_.gamma : 1.0;
  for (int v = 0; v < 256; ++v) {
    const double t = std::pow(v / 255.0, gamma) * 255.0;
    lut_[static_cast<size_t>(v)] = clamp_u8(static_cast<int>(std::lround(t)));
  }
}

void row_converter::reset_page() {
  std::fill(cur_err_.begin(), cur_err_.end(), 0);
  std::fill(next_err_.begin(), next_err_.end(), 0);
  reverse_ = false;
}

const std::vector<uint8_t> &row_converter::convert(const uint8_t *gray_row) {
  if (options_.mode == halftone_mode::graphics) {
    convert_graphics(gray_row);
  } else {
    convert_text(gray_row);
  }
  return out_;
}

void row_converter::convert_text(const uint8_t *gray_row) {
  std::fill(out_.begin(), out_.end(), 0);
  const double a = options_.sharpen_amount;
  for (unsigned x = 0; x < width_px_; ++x) {
    int v = gray_row[x];
    if (a != 0.0) {
      const int left = gray_row[x > 0 ? x - 1 : 0];
      const int right = gray_row[x + 1 < width_px_ ? x + 1 : width_px_ - 1];
      const double sharpened = v + a * (v - (left + right) / 2.0);
      v = clamp_i(static_cast<int>(std::lround(sharpened)), 0, 255);
    } else {
      v = clamp_i(v, 0, 255);
    }
    const unsigned lut_v = lut_[static_cast<size_t>(v)];
    if (lut_v >= options_.threshold) {
      out_[x >> 3] |= static_cast<uint8_t>(1u << (7 - (x & 7)));
    }
  }
}

void row_converter::convert_graphics(const uint8_t *gray_row) {
  std::fill(out_.begin(), out_.end(), 0);
  std::fill(next_err_.begin(), next_err_.end(), 0);
  const int w = static_cast<int>(width_px_);
  const int dir = reverse_ ? -1 : 1;
  for (int i = 0; i < w; ++i) {
    const int x = reverse_ ? (w - 1 - i) : i;
    const int ex = x + 1;  // error buffers have a one-cell border
    int v = static_cast<int>(lut_[static_cast<size_t>(gray_row[x])]) + cur_err_[ex];
    v = clamp_i(v, 0, 255);
    const bool black = v >= 128;
    const int err = v - (black ? 255 : 0);
    if (black) {
      out_[static_cast<size_t>(x) >> 3] |= static_cast<uint8_t>(1u << (7 - (x & 7)));
    }
    cur_err_[ex + dir] += (err * 7) / 16;
    next_err_[ex - dir] += (err * 3) / 16;
    next_err_[ex] += (err * 5) / 16;
    next_err_[ex + dir] += (err * 1) / 16;
  }
  cur_err_.swap(next_err_);
  reverse_ = !reverse_;
}
