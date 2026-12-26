// Tests for the 8-bit grayscale row converter.
#include "lest.hpp"
#include <stdint.h>
#include <vector>
#include "../src/halftone.h"

typedef std::vector<uint8_t> vec;

namespace {

vec text_row(const std::vector<uint8_t> &row, unsigned width,
             double sharpen, double gamma, unsigned threshold) {
  halftone_options o = halftone_options::text_default();
  o.sharpen_amount = sharpen;
  o.gamma = gamma;
  o.threshold = threshold;
  row_converter c(width, o);
  return c.convert(row.data());
}

unsigned count_bits(const vec &data) {
  unsigned n = 0;
  for (uint8_t b : data) {
    for (int i = 0; i < 8; ++i) {
      n += (b >> i) & 1;
    }
  }
  return n;
}

}  // namespace

const lest::test specification[] = {
  "white 8-bit row converts to all-zero bits", [] {
    row_converter c(16, halftone_options::text_default());
    std::vector<uint8_t> row(16, 0);
    EXPECT(( c.convert(row.data()) == vec{0x00, 0x00} ));
    EXPECT(( c.output_bytes() == 2u ));
  },

  "black 8-bit row converts to all-ones bits", [] {
    row_converter c(16, halftone_options::text_default());
    std::vector<uint8_t> row(16, 255);
    EXPECT(( c.convert(row.data()) == vec{0xFF, 0xFF} ));
  },

  "text threshold is 128 with neutral tone curve", [] {
    std::vector<uint8_t> below(16, 127);
    std::vector<uint8_t> at(16, 128);
    EXPECT(( text_row(below, 16, 0.0, 1.0, 128) == vec{0x00, 0x00} ));
    EXPECT(( text_row(at, 16, 0.0, 1.0, 128) == vec{0xFF, 0xFF} ));
  },

  "tone curve gamma lightens midtones", [] {
    std::vector<uint8_t> v160(8, 160);
    std::vector<uint8_t> v100(8, 100);
    EXPECT(( text_row(v160, 8, 0.0, 1.0, 128) == vec{0xFF} ));
    EXPECT(( text_row(v160, 8, 0.0, 1.5, 128) == vec{0x00} ));
    EXPECT(( text_row(v100, 8, 0.0, 1.0, 128) == vec{0x00} ));
    EXPECT(( text_row(v100, 8, 0.0, 0.7, 128) == vec{0xFF} ));
  },

  "unsharp crispens edge pixels", [] {
    std::vector<uint8_t> row = {0, 120, 0, 0, 0, 0, 0, 0};
    EXPECT(( text_row(row, 8, 0.0, 1.0, 128) == vec{0x00} ));
    EXPECT(( text_row(row, 8, 0.5, 1.0, 128) == vec{0x40} ));
  },

  "trailing padding bits are zero", [] {
    std::vector<uint8_t> row(5, 255);
    EXPECT(( text_row(row, 5, 0.5, 1.0, 128) == vec{0xF8} ));
  },

  "graphics error diffusion keeps average density", [] {
    halftone_options o = halftone_options::graphics_default();
    row_converter c(64, o);
    std::vector<uint8_t> gray(64, 128);
    std::vector<uint8_t> white(64, 0);
    std::vector<uint8_t> black(64, 255);

    row_converter wc(64, o);
    EXPECT(( wc.convert(white.data()) == vec(8, 0x00) ));
    row_converter bc(64, o);
    EXPECT(( bc.convert(black.data()) == vec(8, 0xFF) ));

    unsigned ones = 0;
    for (int y = 0; y < 32; ++y) {
      ones += count_bits(c.convert(gray.data()));
    }
    EXPECT(ones >= 922u);
    EXPECT(ones <= 1126u);
  },

  "reset_page clears diffusion state", [] {
    halftone_options o = halftone_options::graphics_default();
    row_converter c(64, o);
    std::vector<uint8_t> row(64, 128);
    vec first = c.convert(row.data());
    c.reset_page();
    vec second = c.convert(row.data());
    EXPECT(second == first);
  },

  "A4-width row works", [] {
    row_converter c(4960, halftone_options::text_default());
    std::vector<uint8_t> row(4960, 0);
    EXPECT(( c.convert(row.data()) == vec(620, 0x00) ));
    EXPECT(( c.output_bytes() == 620u ));
  },
};

int main() {
  return lest::run(specification);
}
