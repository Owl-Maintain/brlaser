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

  "image blue noise maps white and black", [] {
    row_converter c(16, halftone_options::image_blue_noise_default());
    std::vector<uint8_t> white(16, 0), black(16, 255);
    EXPECT(( c.convert(white.data()) == vec{0x00, 0x00} ));
    EXPECT(( c.convert(black.data()) == vec{0xFF, 0xFF} ));
  },

  "image blue noise preserves uniform coverage", [] {
    for (unsigned gray : {64u, 128u, 192u}) {
      row_converter c(128, halftone_options::image_blue_noise_default());
      std::vector<uint8_t> row(128, static_cast<uint8_t>(gray));
      unsigned ones = 0;
      for (int y = 0; y < 128; ++y) {
        ones += count_bits(c.convert(row.data()));
      }
      EXPECT(ones == gray * 64u);
    }
  },

  "image blue noise resets row phase", [] {
    row_converter c(128, halftone_options::image_blue_noise_default());
    std::vector<uint8_t> row(128, 128);
    vec first = c.convert(row.data());
    for (int y = 1; y < 128; ++y) {
      c.convert(row.data());
    }
    c.reset_page();
    vec again = c.convert(row.data());
    EXPECT(again == first);
  },

  "Atkinson keeps white and black pure and is deterministic", [] {
    row_converter c(64, halftone_options::image_atkinson_default());
    std::vector<uint8_t> white(64, 0), black(64, 255), gray(64, 128);
    EXPECT(( c.convert(white.data()) == vec(8, 0x00) ));
    EXPECT(( c.convert(black.data()) == vec(8, 0xFF) ));
    c.reset_page();
    vec run1, run2;
    for (int y = 0; y < 32; ++y) {
      vec out = c.convert(gray.data());
      run1.insert(run1.end(), out.begin(), out.end());
    }
    c.reset_page();
    for (int y = 0; y < 32; ++y) {
      vec out = c.convert(gray.data());
      run2.insert(run2.end(), out.begin(), out.end());
    }
    const unsigned ones = count_bits(run1);
    EXPECT(ones >= 614u);
    EXPECT(ones <= 1229u);
    EXPECT(run1 == run2);
  },

  "Atkinson reset_page restores state", [] {
    row_converter c(64, halftone_options::image_atkinson_default());
    std::vector<uint8_t> row(64, 128);
    vec first = c.convert(row.data());
    for (int y = 1; y < 11; ++y) {
      c.convert(row.data());
    }
    c.reset_page();
    vec again = c.convert(row.data());
    EXPECT(again == first);
  },

  "Atkinson differs from Floyd-Steinberg", [] {
    row_converter at(64, halftone_options::image_atkinson_default());
    row_converter fs(64, halftone_options::graphics_default());
    std::vector<uint8_t> row(64, 128);
    vec a, f;
    for (int y = 0; y < 32; ++y) {
      vec oa = at.convert(row.data());
      a.insert(a.end(), oa.begin(), oa.end());
      vec of = fs.convert(row.data());
      f.insert(f.end(), of.begin(), of.end());
    }
    EXPECT(a != f);
  },

  "diagram clustered dot gives exact tile coverage", [] {
    for (unsigned gray : {64u, 128u, 192u}) {
      row_converter c(12, halftone_options::diagram_clustered_default());
      std::vector<uint8_t> row(12, static_cast<uint8_t>(gray));
      unsigned ones = 0;
      for (int y = 0; y < 12; ++y) {
        ones += count_bits(c.convert(row.data()));
      }
      EXPECT(ones == gray * 9u / 16u);
    }
  },

  "diagram clustered dot resets tile phase", [] {
    row_converter c(12, halftone_options::diagram_clustered_default());
    std::vector<uint8_t> row(12, 128);
    vec first = c.convert(row.data());
    for (int y = 1; y < 12; ++y) {
      c.convert(row.data());
    }
    c.reset_page();
    vec again = c.convert(row.data());
    EXPECT(again == first);
  },

  "smooth gradients gamma lightens midtones", [] {
    halftone_options o = {halftone_mode::smooth_gradients, 0.0, 1.3, 128};
    row_converter c(12, o);
    std::vector<uint8_t> row(12, 128);
    unsigned ones = 0;
    for (int y = 0; y < 12; ++y) {
      ones += count_bits(c.convert(row.data()));
    }
    EXPECT(ones >= 55u);
    EXPECT(ones <= 63u);
    EXPECT(ones < 72u);
    std::vector<uint8_t> white(12, 0), black(12, 255);
    row_converter wc(12, o), bc(12, o);
    EXPECT(( wc.convert(white.data()) == vec{0x00, 0x00} ));
    EXPECT(( bc.convert(black.data()) == vec{0xFF, 0xF0} ));
    EXPECT(halftone_options::smooth_gradients_default().gamma == tuning::kSmoothGamma);
  },

  "high contrast is a hard threshold", [] {
    row_converter c(16, halftone_options::high_contrast_default());
    std::vector<uint8_t> below(16, 127), at(16, 128);
    EXPECT(( c.convert(below.data()) == vec{0x00, 0x00} ));
    EXPECT(( c.convert(at.data()) == vec{0xFF, 0xFF} ));
    EXPECT(halftone_options::high_contrast_default().mode == halftone_mode::high_contrast);
  },

  "narrow and odd widths work for mask modes", [] {
    row_converter b(1, halftone_options::image_blue_noise_default());
    std::vector<uint8_t> one(1, 128);
    vec out = b.convert(one.data());
    EXPECT(out.size() == 1u);
    EXPECT((out[0] & 0x7Fu) == 0u);
    row_converter c(13, halftone_options::diagram_clustered_default());
    std::vector<uint8_t> row(13, 128);
    for (int y = 0; y < 3; ++y) {
      vec o = c.convert(row.data());
      EXPECT(o.size() == 2u);
      EXPECT((o[1] & 0x07u) == 0u);
    }
  },

  "Atkinson and Floyd-Steinberg handle odd and narrow widths", [] {
    const halftone_options modes[] = {halftone_options::image_atkinson_default(),
                                      halftone_options::graphics_default()};
    for (const halftone_options &o : modes) {
      // Width 1 black row gives the single ink bit in the high bit.
      row_converter one(1, o);
      std::vector<uint8_t> black1(1, 255);
      EXPECT(( one.convert(black1.data()) == vec{0x80} ));
      for (unsigned w : {1u, 7u, 13u}) {
        row_converter c(w, o);
        std::vector<uint8_t> row(w, 128);
        const unsigned bytes = (w + 7) / 8;
        const uint8_t unused_mask = static_cast<uint8_t>((1u << (8 - (w % 8 == 0 ? 8 : w % 8))) - 1u);
        for (int y = 0; y < 16; ++y) {
          vec out = c.convert(row.data());
          EXPECT(out.size() == bytes);
          EXPECT((out.back() & unused_mask) == 0u);
        }
      }
    }
  },

  "blue noise wraps rows at 128 and columns at 128", [] {
    row_converter c(129, halftone_options::image_blue_noise_default());
    std::vector<uint8_t> row(129, 128);
    vec first = c.convert(row.data());
    for (int y = 1; y < 128; ++y) {
      c.convert(row.data());
    }
    vec wrapped = c.convert(row.data());
    EXPECT(wrapped == first);
    EXPECT(first.size() == 17u);
    EXPECT((first[16] & 0x80u) == (first[0] & 0x80u));
  },

  "clustered dot wraps rows at 12 and columns at 12", [] {
    row_converter c(13, halftone_options::diagram_clustered_default());
    std::vector<uint8_t> row(13, 128);
    vec first = c.convert(row.data());
    for (int y = 1; y < 12; ++y) {
      c.convert(row.data());
    }
    vec wrapped = c.convert(row.data());
    EXPECT(wrapped == first);
    EXPECT(first.size() == 2u);
    EXPECT(((first[1] >> 3) & 1u) == ((first[0] >> 7) & 1u));
  },
};

int main() {
  return lest::run(specification);
}
