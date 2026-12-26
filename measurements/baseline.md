# Baseline prints — DCP-1610W (2026-12-26)

Environment: macOS 27.4 arm64, Brother DCP-1610W series over Wi-Fi
(192.168.200.51), queue URI
`dnssd://Brother%20DCP-1610W%20series._pdl-datastream._tcp.local./?bidi`.

Test sheet: `build/test-sheet.pdf` from `tools/make-test-sheet.swift` (A4, 1 page:
Sans/Serif 6/7/8/9/10/12 pt, Sans Bold 8/10/12 pt, reversed 8/10 pt, gray
25/50/75 % at 10 pt, 0.25/0.5/1.0 pt hairlines, 1-px checker at 600 dpi,
100 mm ruler).

Scans: 600 dpi, 8-bit grayscale, A4, 4960x7013 px PNG, produced with
`tools/scan-page.m` (ImageCaptureCore; the DCP-1610W ICA plugin exposes
100/150/200/300/400/600 dpi, 600 is its maximum). Files live in
`measurements/scans/` (git-ignored; regenerate by printing and scanning).

## Brother driver — queue `Brother_DCP_1610W_series` (driver 4.0.4, x86_64 via Rosetta)

- Job: `Brother_DCP_1610W_series-919` (72704 bytes), completed 2026-12-26
  09:51:17 +0700.
- Scan: `measurements/scans/baseline-brother.png` (4960x7013, 8-bit gray PNG).
- Observed in the 600 dpi scan crops (full-resolution crops viewed):
  - Sans 6/7/8/9/10/12 pt: crisp, solid stems, open counters; 6 pt is clearly
    legible. Edges are clean with the normal ~1-2 px soft transition of toner
    on paper at 600 dpi.
  - Serif 6/7 pt: legible but thin strokes are faint (Serif 6 pt is the
    weakest row); Serif 8/9/10/12 pt read well.
  - Sans Bold 8/10/12 pt: solid, no visible filling of counters.
  - Reversed 8/10 pt: white text stays open inside black bars.
  - Gray 25 % is very light, 50 % mid, 75 % dark (all visible on the scan).
  - Hairlines 0.25/0.5/1.0 pt: all three horizontal/vertical rules visible.
  - A few toner specks/faint marks appear on the sheet (not driver artifacts).
- Note: this scan is on the same paper/toner/drum as the later baseline and
  fork prints, so comparisons are like-for-like.

## Stock brlaser — queue `DCP1610W_brlaser` (upstream Owl-Maintain/brlaser master edf2770, built arm64)

- Build: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCUPS_FILTER_DIR=/Library/Printers/dcp1610w/Filter -DCUPS_PPD_DIR=/Library/Printers/PPDs/Contents/Resources`; `cmake --build build`; `ctest` 4/4 pass; `lipo -archs build/rastertobrlaser` = `arm64`.
- Installed via `sudo tools/install-macos.sh` (filter `/Library/Printers/dcp1610w/Filter/rastertobrlaser`, PPD `Brother DCP-1610W brlaser.ppd`, queue `DCP1610W_brlaser`). `lpadmin` printed the standard CUPS deprecation warning; queue idle/enabled.
- Job: `DCP1610W_brlaser-920` (72704 bytes), completed 2026-12-26 10:01:33 +0700.
- Scan: `measurements/scans/baseline-stock-brlaser.png` (4960x7013, 8-bit gray PNG).
- Observed in the 600 dpi scan/crop of the 6-10 pt rows: Sans 6-12 pt and Serif 6 pt are crisp and legible; stroke weight and edge appearance look very close to the Brother baseline at this zoom (slightly fuller strokes in some words, e.g. "brown"/"jumps"); gray rows, reversed text, hairlines and ruler all print. Detailed comparison reserved for `measurements/calibration.md` after the fork prints.
