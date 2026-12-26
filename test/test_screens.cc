// Tests for the generated dither screen tables.
#include "lest.hpp"
#include <stdint.h>
#include "../src/screens/bluenoise128.h"
#include "../src/screens/cluster45.h"

namespace {

int blue_below(uint8_t t) {
  int n = 0;
  for (int y = 0; y < 128; ++y) {
    for (int x = 0; x < 128; ++x) {
      if (kBlueNoise128[y][x] < t) ++n;
    }
  }
  return n;
}

int cluster_below(uint8_t t) {
  int n = 0;
  for (int y = 0; y < 12; ++y) {
    for (int x = 0; x < 12; ++x) {
      if (kCluster45[y][x] < t) ++n;
    }
  }
  return n;
}

}  // namespace

const lest::test specification[] = {
  "blue noise mask has a flat histogram", [] {
    int count[256] = {0};
    for (int y = 0; y < 128; ++y) {
      for (int x = 0; x < 128; ++x) {
        ++count[kBlueNoise128[y][x]];
      }
    }
    bool flat = true;
    for (int v = 0; v < 256; ++v) {
      flat = flat && count[v] == 64;
    }
    EXPECT(flat);
    EXPECT(blue_below(0) == 0);
    EXPECT(blue_below(64) == 4096);
    EXPECT(blue_below(128) == 8192);
    EXPECT(blue_below(255) == 255 * 64);
  },

  "cluster 45 tile is a 12x12 45-degree template", [] {
    int maxv = 0;
    for (int y = 0; y < 12; ++y) {
      for (int x = 0; x < 12; ++x) {
        if (kCluster45[y][x] > maxv) maxv = kCluster45[y][x];
      }
    }
    EXPECT(maxv <= 254);
    EXPECT(cluster_below(1) == 1);
    EXPECT(cluster_below(64) == 36);
    EXPECT(cluster_below(128) == 72);
    EXPECT(cluster_below(192) == 108);
    EXPECT(kCluster45[0][0] == 0);
  },
};

int main() {
  return lest::run(specification);
}
