// This file is part of the brlaser printer driver.
//
// Copyright 2014 Peter De Wachter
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

#include "lest.hpp"
#include <algorithm>
#include <string>
#include <vector>
#include "tempfile.h"
#include "../src/job.h"

namespace {

int g_lines_left = 0;

bool one_zero_line(std::vector<uint8_t> &buf) {
  if (g_lines_left <= 0) {
    return false;
  }
  --g_lines_left;
  std::fill(buf.begin(), buf.end(), 0);
  return true;
}

page_params default_params() {
  page_params p = {};
  p.num_copies = 1;
  p.resolution = 600;
  p.page_speed = 0;
  p.ras1200 = false;
  p.duplex = false;
  p.tumble = false;
  p.economode = false;
  p.density_adjust = 0;
  p.sourcetray = "AUTO";
  p.mediatype = "Plain";
  p.papersize = "A4";
  p.less_paper_curl = false;
  p.fix_intensity = false;
  return p;
}

std::string encode_one_page(const page_params &p) {
  tempfile f;
  {
    job j(f.file(), "name");
    g_lines_left = 1;
    j.encode_page(p, 1, 1, one_zero_line);
  }
  const std::vector<uint8_t> bytes = f.data();
  return std::string(bytes.begin(), bytes.end());
}

bool contains(const std::string &haystack, const std::string &needle) {
  return haystack.find(needle) != std::string::npos;
}

}  // namespace

const lest::test specification[] = {
  "An empty job produces no output",
  [] {
    tempfile f;
    {
      job j(f.file(), "name");
    }
    EXPECT(f.data().empty());
  },

  "PJL reports quality settings defaults",
  [] {
    const std::string out = encode_one_page(default_params());
    EXPECT(contains(out, "@PJL SET LESSPAPERCURL=OFF"));
    EXPECT(contains(out, "@PJL SET FIXINTENSITYUP=OFF"));
    EXPECT(contains(out, "@PJL SET TRANSFERLEVELUP=ON"));
    EXPECT(contains(out, "@PJL TRANSFERLEVEL=0"));
    EXPECT(contains(out, "@PJL SET MEDIATYPE=REGULAR"));
    EXPECT(contains(out, "@PJL SET ECONOMODE = OFF"));
  },

  "PJL reports enabled improvement settings",
  [] {
    page_params p = default_params();
    p.less_paper_curl = true;
    p.fix_intensity = true;
    const std::string out = encode_one_page(p);
    EXPECT(contains(out, "@PJL SET LESSPAPERCURL=ON"));
    EXPECT(contains(out, "@PJL SET FIXINTENSITYUP=ON"));
  },

  "page_params equality includes new fields",
  [] {
    page_params a = default_params();
    page_params b = default_params();
    EXPECT(a == b);
    b.less_paper_curl = true;
    EXPECT(!(a == b));
    b = a;
    b.fix_intensity = true;
    EXPECT(!(a == b));
  },

  "pjl_media_type maps Brother names",
  [] {
    EXPECT(pjl_media_type("Plain") == "REGULAR");
    EXPECT(pjl_media_type("Recycled") == "RECYCLED");
    EXPECT(pjl_media_type("THIN") == "THIN");
  },

  "HQ1200 header mirrors DCP-1610W",
  [] {
    page_params p = default_params();
    p.resolution = 1200;
    p.page_speed = 2;
    p.ras1200 = true;
    const std::string out = encode_one_page(p);
    EXPECT(contains(out, "@PJL SET RESOLUTION = 1200\n"));
    EXPECT(contains(out, "@PJL SET PAPERFEEDSPEED = FULL\n"));
    EXPECT(!contains(out, "RAS1200MODE"));
    EXPECT(!contains(out, "\033&u"));
    EXPECT(!contains(out, "\033*t"));
  },
};

int main() {
  return lest::run(specification);
}
