/* Test helper: write a 600 dpi CUPS raster with uniform gray rows.
 * Usage: mkrast8 <out.raster> <width> <height> <gray 0-255> [bits=8]
 *                [int13=0] [int14=0] [int15=0] [pages=1] [int0=0] [int1=0]
 * int13 selects the print preset, int14/int15 set the LESSPAPERCURL /
 * FIXINTENSITYUP header integers, pages repeats the page, int0 selects the
 * Image dither and int1 the Diagram screen.
 */
#include <cups/raster.h>
#include <cups/cups.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

int main(int argc, char **argv) {
  if (argc < 5) {
    fprintf(stderr, "usage: mkrast8 <out.raster> <width> <height> <gray> [bits=8] [int13] [int14] [int15] [pages] [int0] [int1]\n");
    return 2;
  }
  const char *path = argv[1];
  unsigned width = (unsigned)strtoul(argv[2], NULL, 10);
  unsigned height = (unsigned)strtoul(argv[3], NULL, 10);
  unsigned gray = (unsigned)strtoul(argv[4], NULL, 10);
  unsigned bits = argc > 5 ? (unsigned)strtoul(argv[5], NULL, 10) : 8;
  unsigned int13 = argc > 6 ? (unsigned)strtoul(argv[6], NULL, 10) : 0;
  unsigned int14 = argc > 7 ? (unsigned)strtoul(argv[7], NULL, 10) : 0;
  unsigned int15 = argc > 8 ? (unsigned)strtoul(argv[8], NULL, 10) : 0;
  unsigned pages = argc > 9 ? (unsigned)strtoul(argv[9], NULL, 10) : 1;
  unsigned int0 = argc > 10 ? (unsigned)strtoul(argv[10], NULL, 10) : 0;
  unsigned int1 = argc > 11 ? (unsigned)strtoul(argv[11], NULL, 10) : 0;
  if (width == 0 || height == 0 || gray > 255 || (bits != 8 && bits != 1) || pages == 0) {
    fprintf(stderr, "mkrast8: invalid arguments\n");
    return 2;
  }
  int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0) {
    perror("open");
    return 1;
  }
  cups_raster_t *r = cupsRasterOpen(fd, CUPS_RASTER_WRITE);
  if (!r) {
    fprintf(stderr, "mkrast8: cupsRasterOpen failed\n");
    close(fd);
    return 1;
  }
  cups_page_header2_t h;
  memset(&h, 0, sizeof(h));
  h.HWResolution[0] = 600;
  h.HWResolution[1] = 600;
  h.PageSize[0] = 595;
  h.PageSize[1] = 842;
  h.NumCopies = 1;
  h.cupsWidth = width;
  h.cupsHeight = height;
  h.cupsBitsPerColor = bits;
  h.cupsBitsPerPixel = bits;
  h.cupsNumColors = 1;
  h.cupsBytesPerLine = bits == 1 ? (width + 7) / 8 : width;
  h.cupsColorOrder = CUPS_ORDER_CHUNKED;
  h.cupsColorSpace = CUPS_CSPACE_K;
  h.cupsCompression = 0;
  strncpy(h.MediaType, "Plain", sizeof(h.MediaType) - 1);
  h.cupsMediaType = 1;
  strncpy(h.cupsPageSizeName, "iso_a4_210x297mm", sizeof(h.cupsPageSizeName) - 1);
  h.cupsInteger[0] = int0;
  h.cupsInteger[1] = int1;
  h.cupsInteger[13] = int13;
  h.cupsInteger[14] = int14;
  h.cupsInteger[15] = int15;
  unsigned char *row = (unsigned char *)malloc(h.cupsBytesPerLine);
  if (!row) {
    cupsRasterClose(r);
    close(fd);
    return 1;
  }
  memset(row, bits == 1 ? (gray >= 128 ? 0xFF : 0x00) : (int)gray, h.cupsBytesPerLine);
  for (unsigned p = 0; p < pages; ++p) {
    if (!cupsRasterWriteHeader2(r, &h)) {
      fprintf(stderr, "mkrast8: write header failed\n");
      free(row);
      cupsRasterClose(r);
      close(fd);
      return 1;
    }
    for (unsigned y = 0; y < height; ++y) {
      if (!cupsRasterWritePixels(r, row, h.cupsBytesPerLine)) {
        fprintf(stderr, "mkrast8: write pixels failed\n");
        free(row);
        cupsRasterClose(r);
        close(fd);
        return 1;
      }
    }
  }
  free(row);
  cupsRasterClose(r);
  close(fd);
  return 0;
}
