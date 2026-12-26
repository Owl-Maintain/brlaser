// PPD integration test: verifies the print preset/sub-option choices land in
// the CUPS raster header the filter reads (cupsInteger0/1/12/13, HWResolution).
#include <cups/cups.h>
#include <cups/ppd.h>
#include <cups/raster.h>
#include <stdio.h>
#include <string.h>

namespace {

int g_failures = 0;
ppd_file_t *g_ppd = nullptr;

#define CHECK(cond)                                                           \
  do {                                                                        \
    if (!(cond)) {                                                            \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
      ++g_failures;                                                           \
    }                                                                         \
  } while (0)

int interpret_cb(cups_page_header2_t *header, int preferred_bits) {
  (void)header;
  (void)preferred_bits;
  return 0;
}

bool interpret(const char *quality, const char *sub_name, const char *sub_value,
               cups_page_header2_t *h) {
  cups_option_t *opts = nullptr;
  int n = 0;
  n = cupsAddOption("PageSize", "A4", n, &opts);
  if (quality) {
    n = cupsAddOption("brlaserQuality", quality, n, &opts);
  }
  if (sub_name) {
    n = cupsAddOption(sub_name, sub_value, n, &opts);
  }
  memset(h, 0, sizeof(*h));
  ppdMarkDefaults(g_ppd);
  for (int i = 0; i < n; ++i) {
    ppdMarkOption(g_ppd, opts[i].name, opts[i].value);
  }
  const int rc = cupsRasterInterpretPPD(h, g_ppd, n, opts, interpret_cb);
  cupsFreeOptions(n, opts);
  return rc == 0;
}

}  // namespace

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: test_ppd <br1610.ppd>\n");
    return 2;
  }
  g_ppd = ppdOpenFile(argv[1]);
  if (!g_ppd) {
    fprintf(stderr, "cannot open PPD %s\n", argv[1]);
    return 2;
  }

  cups_page_header2_t h;

  // Defaults: 600 dpi, TextSharp, sub-options 0.
  CHECK(interpret(nullptr, nullptr, nullptr, &h));
  CHECK(h.HWResolution[0] == 600 && h.HWResolution[1] == 600);
  CHECK(h.cupsInteger[13] == 0);
  CHECK(h.cupsInteger[0] == 0);
  CHECK(h.cupsInteger[1] == 0);

  // Image + Image dithering sub-option.
  CHECK(interpret("Image", nullptr, nullptr, &h));
  CHECK(h.cupsInteger[13] == 2);
  CHECK(h.cupsInteger[0] == 0);
  CHECK(interpret("Image", "brlaserImageDither", "Atkinson", &h));
  CHECK(h.cupsInteger[13] == 2);
  CHECK(h.cupsInteger[0] == 1);

  // Diagram: HQ1200 override (gate OPEN) and Diagram screening sub-option.
  CHECK(interpret("Diagram", nullptr, nullptr, &h));
  CHECK(h.cupsInteger[13] == 3);
  CHECK(h.HWResolution[0] == 1200 && h.HWResolution[1] == 1200);
  CHECK(h.cupsInteger[12] == 2);
  CHECK(h.cupsInteger[1] == 0);
  CHECK(interpret("Diagram", "brlaserDiagramScreen", "ClusteredDot", &h));
  CHECK(h.cupsInteger[13] == 3);
  CHECK(h.cupsInteger[1] == 1);
  CHECK(h.HWResolution[0] == 1200 && h.HWResolution[1] == 1200);

  // Remaining presets.
  CHECK(interpret("SmoothGradients", nullptr, nullptr, &h));
  CHECK(h.cupsInteger[13] == 4);
  CHECK(interpret("HighContrast", nullptr, nullptr, &h));
  CHECK(h.cupsInteger[13] == 5);
  CHECK(interpret("Graphics", nullptr, nullptr, &h));
  CHECK(h.cupsInteger[13] == 1);
  CHECK(interpret("TextSharp", nullptr, nullptr, &h));
  CHECK(h.cupsInteger[13] == 0);
  CHECK(h.HWResolution[0] == 600 && h.HWResolution[1] == 600);

  ppdClose(g_ppd);
  if (g_failures != 0) {
    fprintf(stderr, "test_ppd: %d failure(s)\n", g_failures);
    return 1;
  }
  printf("test_ppd: OK\n");
  return 0;
}
