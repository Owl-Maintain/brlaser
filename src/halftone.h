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

#ifndef HALFTONE_H
#define HALFTONE_H

#include <stddef.h>
#include <stdint.h>
#include <vector>
#include "tuning.h"

enum class halftone_mode : uint8_t {
  text_sharp = 0,
  graphics = 1,
  image_blue_noise = 2,
  image_atkinson = 3,
  diagram_blue_noise = 4,
  diagram_clustered = 5,
  smooth_gradients = 6,
  high_contrast = 7,
};

// Kept a C++11 aggregate (fields only, static factories) so callers and tests
// can brace-initialize it in field order: mode, sharpen_amount, gamma, threshold.
struct halftone_options {
  halftone_mode mode;
  double sharpen_amount;
  double gamma;
  unsigned threshold;

  static halftone_options text_default();
  static halftone_options graphics_default();
  static halftone_options image_blue_noise_default();
  static halftone_options image_atkinson_default();
  static halftone_options diagram_blue_noise_default();
  static halftone_options diagram_clustered_default();
  static halftone_options smooth_gradients_default();
  static halftone_options high_contrast_default();
};

// Converts one row of 8-bit grayscale (0 = white ... 255 = black) into a
// packed 1-bit row (MSB-first, bit set = ink) for the existing line encoder.
class row_converter {
 public:
  row_converter(unsigned width_px, const halftone_options &options);

  // Returns the packed row: (width_px + 7) / 8 bytes, unused trailing bits 0.
  const std::vector<uint8_t> &convert(const uint8_t *gray_row);

  void reset_page();

  unsigned output_bytes() const {
    return static_cast<unsigned>((static_cast<size_t>(width_px_) + 7) / 8);
  }

 private:
  void convert_text(const uint8_t *gray_row);
  void convert_graphics(const uint8_t *gray_row);
  void convert_blue_noise(const uint8_t *gray_row);
  void convert_cluster(const uint8_t *gray_row);
  void convert_atkinson(const uint8_t *gray_row);

  unsigned width_px_;
  halftone_options options_;
  std::vector<uint8_t> out_;
  std::vector<uint8_t> lut_;
  std::vector<int> cur_err_;
  std::vector<int> next_err_;
  std::vector<int> next2_err_;
  bool reverse_;
  unsigned row_;
};

#endif  // HALFTONE_H
