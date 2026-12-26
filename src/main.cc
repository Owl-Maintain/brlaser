// This file is part of the brlaser printer driver.
//
// Copyright 2013 Peter De Wachter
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

#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <cups/raster.h>
#include <algorithm>
#include <functional>
#include <string>
#include <array>
#include <map>
#include "config.h"
#include "job.h"
#include "debug.h"
#include "halftone.h"

#ifndef O_BINARY
#define O_BINARY 0
#endif


namespace {

cups_raster_t *ras;
volatile sig_atomic_t interrupted = 0;


void sigterm_handler(int sig) {
  interrupted = 1;
}


bool next_line(std::vector<uint8_t> &buf) {
  if (interrupted) {
    return false;
  }
  return cupsRasterReadPixels(ras, buf.data(), buf.size()) == buf.size();
}


bool plain_ascii_string(const char *str) {
  bool result = true;
  for (; result && *str; str++) {
    result = *str >= 32 && *str <= 126;
  }
  return result;
}

std::string ascii_job_name(const char *job_id, const char *job_user, const char *job_name) {
  std::array<const char *, 3> parts = {{
    job_id,
    job_user,
    job_name
  }};
  std::string result;
  for (const char *part : parts) {
    if (*part && plain_ascii_string(part)) {
      if (!result.empty()) {
        result += '/';
      }
      result += part;
    }
  }
  if (result.empty()) {
    result = "brlaser";
  }
  const int max_size = 79;
  if (result.size() > max_size) {
    result.resize(max_size);
  }
  return result;
}

page_params build_page_params(const cups_page_header2_t &header) {
  static const std::array<std::string, 6> sources = {{
    "AUTO", "T1", "T2", "T3", "MP", "MANUAL"
  }};
  static const std::map<std::string, std::string> sizes = {
    { "A4", "A4" },
    { "A5", "A5" },
    { "A6", "A6" },
    { "B5", "B5" },
    { "B6", "B6" },
    { "EnvC5", "C5" },
    { "EnvMonarch", "MONARCH" },
    { "EnvPRC5", "DL" },
    { "EnvDL", "DL" },
    { "Executive", "EXECUTIVE" },
    { "Legal", "LEGAL" },
    { "Letter", "LETTER" }
  };

  page_params p = { };
  p.num_copies = header.NumCopies;
  p.resolution = header.HWResolution[0];
  p.page_speed = header.cupsInteger[12];
  p.ras1200 = (p.resolution == 1200 && p.page_speed == 2);
  p.economode = header.cupsInteger[10];
  p.less_paper_curl = header.cupsInteger[14] != 0;
  p.fix_intensity = header.cupsInteger[15] != 0;
  p.density_adjust = (header.cupsInteger[11] - 100);
  p.mediatype = header.MediaType;
  p.duplex = header.Duplex;
  p.tumble = header.Tumble;

  if (header.MediaPosition < sources.size())
    p.sourcetray = sources[header.MediaPosition];
  else
    p.sourcetray = sources[0];

  auto size_it = sizes.find(header.cupsPageSizeName);
  if (size_it != sizes.end())
    p.papersize = size_it->second;
  else
    p.papersize = "A4";

  return p;
}

halftone_options options_from_header(const cups_page_header2_t &header) {
  switch (header.cupsInteger[13]) {
    case 1:
      return halftone_options::graphics_default();
    case 2:
      return header.cupsInteger[0] == 1
          ? halftone_options::image_atkinson_default()
          : halftone_options::image_blue_noise_default();
    case 3:
      return header.cupsInteger[1] == 1
          ? halftone_options::diagram_clustered_default()
          : halftone_options::diagram_blue_noise_default();
    case 4:
      return halftone_options::smooth_gradients_default();
    case 5:
      return halftone_options::high_contrast_default();
    default:
      return halftone_options::text_default();
  }
}

bool supported_format(const cups_page_header2_t &header) {
  const bool one_bit = header.cupsBitsPerPixel == 1
      && header.cupsBitsPerColor == 1
      && header.cupsNumColors == 1
      && header.cupsBytesPerLine <= 10000;
  const bool gray8 = header.cupsBitsPerColor == 8
      && header.cupsBitsPerPixel == 8
      && header.cupsNumColors == 1
      && header.cupsColorSpace == CUPS_CSPACE_K
      && header.cupsWidth > 0
      && header.cupsWidth <= 32768
      && header.cupsBytesPerLine >= header.cupsWidth
      && header.cupsBytesPerLine <= 32768;
  return one_bit || gray8;
}

struct gray8_state {
  row_converter *converter;
  size_t raw_bytes;
};

gray8_state g_gray8 = {nullptr, 0};
std::vector<uint8_t> g_raw_row;

bool next_line_gray8(std::vector<uint8_t> &buf) {
  if (interrupted) {
    return false;
  }
  if (g_raw_row.size() != g_gray8.raw_bytes) {
    g_raw_row.resize(g_gray8.raw_bytes);
  }
  if (cupsRasterReadPixels(ras, g_raw_row.data(), g_raw_row.size()) != g_raw_row.size()) {
    return false;
  }
  const std::vector<uint8_t> &packed = g_gray8.converter->convert(g_raw_row.data());
  if (buf.size() != packed.size()) {
    buf.resize(packed.size());
  }
  std::copy(packed.begin(), packed.end(), buf.begin());
  return true;
}

}  // namespace


int main(int argc, char *argv[]) {
  fprintf(stderr, "INFO: %s version %s\n", PACKAGE, VERSION);

  if (argc != 6 && argc != 7) {
      fprintf(stderr, "ERROR: rastertobrlaser job-id user title copies options [file]\n");
      fprintf(stderr, "INFO: This program is a CUPS filter. It is not intended to be run manually.\n");
      return 1;
  }
  const char *job_id = argv[1];
  const char *job_user = argv[2];
  const char *job_name = argv[3];
  // const int job_copies = atoi(argv[4]);
  // const char *job_options = argv[5];
  const char *job_filename = argv[6];
  // const char *job_charset = getenv("CHARSET");

  signal(SIGTERM, sigterm_handler);
  signal(SIGPIPE, SIG_IGN);

  int fd = STDIN_FILENO;
  if (job_filename) {
    fd = open(job_filename, O_RDONLY | O_BINARY);
    if (fd < 0) {
      fprintf(stderr, "ERROR: " PACKAGE ": Unable to open raster file\n");
      return 1;
    }
  }

#ifdef __OpenBSD__
  if (pledge("stdio", nullptr) != 0) {
    fprintf(stderr, "ERROR: " PACKAGE ": pledge failed\n");
    return 1;
  }
#endif

  ras = cupsRasterOpen(fd, CUPS_RASTER_READ);
  if (!ras) {
    fprintf(stderr, "DEBUG: " PACKAGE ": Cannot read raster data. Most likely an earlier filter in the pipeline failed.\n");
    return 1;
  }

  {
    job job(stdout, ascii_job_name(job_id, job_user, job_name));
    cups_page_header2_t header;
    while (!interrupted && cupsRasterReadHeader2(ras, &header)) {
      if (!supported_format(header)) {
        fprintf(stderr, "ERROR: " PACKAGE ": Page %d: Bogus raster data.\n", job.pages() + 1);
        dump_page_header(header);
        return 1;
      }
      if (job.pages() == 0) {
        fprintf(stderr, "DEBUG: " PACKAGE ": Page header of first page\n");
        dump_page_header(header);
      }
      const page_params params = build_page_params(header);
      if (header.cupsBitsPerPixel == 8) {
        row_converter conv(header.cupsWidth, options_from_header(header));
        g_gray8.converter = &conv;
        g_gray8.raw_bytes = header.cupsBytesPerLine;
        g_raw_row.clear();
        job.encode_page(params, header.cupsHeight, conv.output_bytes(), next_line_gray8);
        g_gray8.converter = nullptr;
      } else {
        job.encode_page(params, header.cupsHeight, header.cupsBytesPerLine, next_line);
      }
      fprintf(stderr, "PAGE: %d %d\n", job.pages(), header.NumCopies);
    }

    if (job.pages() == 0) {
      fprintf(stderr, "ERROR: " PACKAGE ": No pages were found.\n");
    }
  }

  fflush(stdout);
  if (ferror(stdout)) {
    fprintf(stderr, "DEBUG: " PACKAGE ": Could not write print data. Most likely the CUPS backend failed.\n");
    return 1;
  }
  return 0;
}
