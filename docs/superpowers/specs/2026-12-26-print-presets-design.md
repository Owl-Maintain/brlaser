# DCP-1610W print presets (Image / Diagram / Smooth gradients / High contrast) — design

Date: 2026-12-26
Status: approved in conversation (Option B layout + HQ1200 Phase 0 gated)

## Why

The fork currently offers two 8-bit modes: `TextSharp` (threshold, best for
text) and `Graphics` (Floyd–Steinberg). Print dialog users need application
presets that pick the right halftoning for other content:

- **Image** — photos/continuous-tone: blue-noise dithering or Atkinson
  diffusion.
- **Diagram** — line art / charts: HQ1200 (1200×600-class) plus blue-noise or
  clustered-dot screening.
- **Smooth gradients** — clustered-dot AM screening with dot-gain
  compensation, so tints track requested coverage.
- **High-contrast** — zero-dither hard thresholding.

## Goals

- PPD-level options visible in macOS Print Dialog under Printer Features.
- Keep `TextSharp` as default; existing `Graphics` behavior unchanged.
- Algorithms implemented in `src/halftone.*`; deterministic, O(1)/pixel, no
  external libraries at runtime.
- Smooth gradients dot-gain gamma calibrated on the DCP-1610W from printed
  ramp + 600 dpi scan.
- Diagram uses HQ1200 only if Phase 0 proves geometry correct on this printer;
  otherwise falls back to 600 dpi and says so in docs.

## Non-goals

- Color, duplex, print quality improvements outside these presets.
- Replacing TextSharp with HighContrast; both exist (TextSharp keeps unsharp +
  gamma 0.9; HighContrast is pure threshold, gamma 1.0, no sharpening).
- Brother's measured halftone tables (not copied).

## Constraints

- GPL-2.0-or-later; generated screens are our own (tool + committed headers).
- PPD options are global in `brlaser.drv.in`; follow existing pattern
  (`Option "brlaserX/Label" PickOne AnySetup 10`, `cupsIntegerN` keys).
- `cupsInteger10..15` are taken (10 economode, 11 density, 12 HQ flag,
  13 print mode, 14 curl, 15 fixing). Use `cupsInteger0` for Image dither and
  `cupsInteger1` for Diagram screening; `cupsInteger2` temporarily for the HQ
  probe option (removed before finish).
- Physical prints/scans need operator: sudo install (password), page swaps on
  scanner glass. `tools/scan-page.m` scans A4 at 600 dpi (DCP max).
- Baseline scans and test sheets: `measurements/scans/baseline-brother.png`,
  `baseline-stock-brlaser.png`, `fork-v2.png`; `build/test-sheet.pdf`.
- Printer host is 192.168.200.51; queue `DCP1610W_brlaser`; Brother fallback
  queue untouched.

## Approaches

1. **Option B — preset + sub-options (chosen).** Top-level `brlaserQuality`
   choices: TextSharp, Graphics, Image, Diagram, SmoothGradients,
   HighContrast; sub-options `brlaserImageDither` (BlueNoise default /
   Atkinson) and `brlaserDiagramScreen` (BlueNoise default / ClusteredDot).
   Downside: sub-options are always shown (PPD has no conditional UI).
2. **Option A — flat dropdown** with one choice per variant
   (ImageBlueNoise, ImageAtkinson, DiagramBlueNoise, …). Rejected: 8 choices,
   no preset grouping.
3. **Separate queues per mode** — not print-dialog selectable without adding
   printers; rejected.

## Design

### PPD (`brlaser.drv.in` → `build/ppd/br1610.ppd`)

`Option "brlaserQuality/Print Mode" PickOne AnySetup 10`:
- `TextSharp/Text (sharp)` default → `/cupsInteger13 0`
- `Graphics/Graphics (smooth)` → `/cupsInteger13 1`
- `Image/Image` → `/cupsInteger13 2`
- `Diagram/Diagram (HQ1200)` → `/HWResolution[1200 1200]/cupsInteger12 2/cupsInteger13 3`
  (Phase 0 gate: only include `HWResolution[1200 1200]/cupsInteger12 2` if HQ
  geometry passes; otherwise `/cupsInteger13 3` only and label
  `Diagram/Diagram`.)
- `SmoothGradients/Smooth gradients` → `/cupsInteger13 4`
- `HighContrast/High contrast` → `/cupsInteger13 5`

Sub-options:
- `Option "brlaserImageDither/Image dithering" PickOne AnySetup 10`:
  `*Choice "BlueNoise/Blue noise" "<</cupsInteger0 0>>setpagedevice"`,
  `Choice "Atkinson/Atkinson diffusion" "<</cupsInteger0 1>>setpagedevice"`.
- `Option "brlaserDiagramScreen/Diagram screening" PickOne AnySetup 10`:
  `*Choice "BlueNoise/Blue noise" "<</cupsInteger1 0>>setpagedevice"`,
  `Choice "ClusteredDot/Clustered dot" "<</cupsInteger1 1>>setpagedevice"`.

`brlaserQuality` stays defined after `Resolution` so its Diagram choice's
`HWResolution` merges last in `cupsRasterInterpretPPD`; pinned by test
`test/test_ppd.cc` (if CUPS merges in another order, move the option definition
to the end so Diagram wins).

### Halftone engine (`src/halftone.{h,cc}`, `src/tuning.h`, `src/screens/`)

- `halftone_mode` adds: `image_blue_noise = 2`, `image_atkinson = 3`,
  `diagram_blue_noise = 4`, `diagram_clustered = 5`, `smooth_gradients = 6`,
  `high_contrast = 7` (existing `text_sharp = 0`, `graphics = 1`).
- `halftone_options` keeps the same fields (mode, sharpen_amount, gamma,
  threshold) and stays a C++11 aggregate; new static factories:
  `image_blue_noise_default()`, `image_atkinson_default()`,
  `diagram_blue_noise_default()`, `diagram_clustered_default()`,
  `smooth_gradients_default()`, `high_contrast_default()`.
  - Image/Diagram factories: sharpen 0, gamma 1.0, threshold 128.
  - `smooth_gradients_default()`: sharpen 0, gamma = `tuning::kSmoothGamma`
    (initial 1.3, calibrated), threshold 128.
  - `high_contrast_default()`: sharpen 0, gamma 1.0, threshold 128.
- `row_converter` additions: `unsigned row_` (reset in `reset_page()`),
  `std::vector<int> next2_err_` (size width+3; other error buffers width+3),
  `convert_blue_noise()`, `convert_cluster()`, `convert_atkinson()`.
  - Dispatch in `convert()`: graphics → FS; image_atkinson → Atkinson;
    image_blue_noise/diagram_blue_noise → blue noise; diagram_clustered/
    smooth_gradients → cluster; text_sharp/high_contrast → existing text path.
  - Mask rule for both stateless screens: `v = lut_[gray[x]]`; ink when
    `v == 255 || v > mask[row_ % H][x % W]`; `row_++` after each row.
  - Blue noise uses `kBlueNoise128[128][128]`; cluster uses
    `kCluster45[12][12]`.
  - Atkinson (left→right, no serpentine): threshold 128, `err = v - (black ?
    255 : 0)`, add `err / 8` to (x+1,y), (x+2,y), (x-1,y+1), (x,y+1),
    (x+1,y+1), (x,y+2); remaining 2/8 discarded. Error buffers rotate
    cur→next→next2 at row end; reset_page clears all.
- `src/screens/bluenoise128.h`: generated 128×128 void-and-cluster mask
  (Ulichney), threshold bytes `rank * 256 / 16384`, each byte 0..255 appears
  exactly 64 times. Generator `tools/gen_screens.cc` (C++11, deterministic
  MT19937 seed, Gaussian sigma 1.9, wrap-around, initial 10% ones, relax, rank
  down/up).
- `src/screens/cluster45.h`: generated 12×12 tile, 45° clustered-dot lattice
  with centers (0,0) and (6,6), pitch sqrt(72) px (≈70.7 lpi at 600 dpi);
  threshold byte `rank * 256 / 144` (0..254), pixels sorted by Euclidean
  distance to nearest center on torus. Coverage exact: 64/128/192 → 25/50/75%.
- Dot-gain compensation: SmoothGradients uses the gamma tone LUT (same formula
  as TextSharp: `round(255 * (v/255)^gamma)`); `tuning::kSmoothGamma` initial
  1.3, calibrated by printed ramp + scan fit. Endpoints stay 0/255 (special
  case `v == 255`).

### Filter mapping (`src/main.cc`)

`options_from_header(header)` switches on `header.cupsInteger[13]`:
0/default → text_default; 1 → graphics_default; 2 → Image: `cupsInteger[0] == 1`
? image_atkinson_default : image_blue_noise_default; 3 → Diagram:
`cupsInteger[1] == 1` ? diagram_clustered_default :
diagram_blue_noise_default; 4 → smooth_gradients_default; 5 →
high_contrast_default. Header validation and page loop unchanged.

### HQ1200 Phase 0 (gated before Diagram HQ)

Current brlaser ras1200 header: `RAS1200MODE=TRUE`, `RESOLUTION=600`,
`ESC&u1200D`, `ESC*t600R` (issue #38/#97 report quarter/double-size output on
other models). Brother's own DCP-1610W filter for its HQ choice emits
`RESOLUTION=1200`, `PAPERFEEDSPEED=FULL` with no `RAS1200MODE`, `&u`, or `*t`
(measured earlier). Upstream candidates: PR #75 (`RESOLUTION=1200` +
`PAPERFEEDSPEED=HALF`, rest same), issue #97 (`RAS1200MODE=FALSE`,
`RESOLUTION=1200`, `PAPERFEEDSPEED=HALF`, `ESC&u1200D`, `ESC*t1200R`).

Gate procedure: print test sheet at `Resolution=1200x600dpi`, scan at 600 dpi,
measure the 100 mm ruler span (expected 2362 px at 1:1, ±1 mm) and compare
longest horizontal dark-run with the 600 dpi baseline; all rows must fit.
1. Probe current header. If correct → keep, no fix.
2. Else implement DCP-1610W-style candidate (mirrors Brother capture) with
   tests; print/scan/measure.
3. Else add temporary PPD probe option `brlaserHQMode` (cupsInteger[2]) with
   variants: 0 current, 1 Brother-style, 2 Brother PJL + `&u1200D`/`*t1200R`,
   3 PR #75 (`RES1200`+`HALF`, keep `RAS1200MODE`/`&u1200D`/`*t600R`), 4
   plain-1200 (#97). Print each, pick the one with ruler ratio 1.00 ±1%, all
   rows visible; hardcode winner, remove probe option; record in
   `measurements/hq1200.md`.
4. If none passes → gate closed: Diagram omits HWResolution override (600 dpi)
   and README/measurements record HQ1200 as broken; Diagram still ships with
   blue-noise / clustered-dot at 600 dpi.

### Tests & validation

- `test/test_screens.cc`: blue-noise table 128×128, bytes 0..255 each exactly
  64 times; cluster mask 12×12, max ≤ 254, coverage counts 36/72/108 of 144
  for gray 64/128/192 (or via converter).
- `test/test_halftone.cc` new cases: blue noise white/black, gray coverage
  v/256 (128/64/192 over full 128-row tile), determinism, reset_page; Atkinson
  white/black, determinism, 50% gray density in 35–60%, reset_page resets
  3-row state; cluster exact 25/50/75% on 12×12 tile, reset_page resets row
  phase; smooth gradients 128 → coverage ~ lut[128]/256 (~41% for gamma 1.3)
  and less than 50%; high contrast 127→0x00, 128→0xFF; existing tests stay.
- `test/test_ppd.cc`: uses libcups `ppdOpenFile` + `cupsRasterInterpretPPD` on
  `build/ppd/br1610.ppd`: defaults → 600×600, cupsInteger13=0; Image+Atkinson →
  c13=2,c0=1; Image default → c13=2,c0=0; Diagram → c13=3, HWResolution
  1200×1200, c12=2 (if gate open), Diagram+ClusteredDot → c1=1;
  SmoothGradients → c13=4; HighContrast → c13=5.
- `test/test_8bit_e2e.sh`: extend `mkrast8` with optional trailing int0/int1
  (keep existing positional args working); assert Image BlueNoise vs Atkinson
  outputs differ, HighContrast vs TextSharp differ, and SmoothGradients runs;
  Diagram accepted. Existing cases unchanged.
- `test/test_job.cc`: HQ header unit tests for the chosen Phase 0 header.
- Physical calibration: `tools/make-ramp-sheet.swift` (A4, 11–21 gray patches
  labelled with coverage) → print SmoothGradients, scan 600 dpi,
  `tools/fit_dotgain.py` suggests `kSmoothGamma`; update tuning.h, reprint
  verify within ±5% absolute 10–90%. Mode sheet: `tools/make-mode-sheet.swift`
  (gray ramp, photo-like tonal shapes, hatching/1 px lines, ruler) printed
  with Image (both), Diagram (both if gate open), SmoothGradients,
  HighContrast; scans stored and observations in `measurements/presets.md`.
- Acceptance: all ctest green; existing TextSharp/Graphics unit expectations
  unchanged; tests confirm each PPD choice maps to its algorithm; physical
  checks recorded (dot-gain error, Diagram ruler, visual notes).

## What's left to the builder

Task order, exact signatures/assertions/commands and expected outputs are in
`docs/superpowers/plans/2026-12-26-print-presets.md`. Phase 0 HQ outcome
(open/closed) is decided by physical measurement during Task 4; Task 5 (PPD
Diagram choice) must use that ruling. Dot-gain gamma final value comes from
Task 6 calibration.
