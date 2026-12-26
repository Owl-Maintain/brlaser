# DCP-1610W sharp-text driver (brlaser fork) — design

Date: 2026-12-26
Status: approved in conversation (user: "sure")

## Why

- This Mac runs macOS 27.4 (arm64). The Brother DCP-1610W print path is
  x86_64-only: `rastertobrother1210` (filter, 2015), `commandtobrother`,
  `BRMLQuality12.bundle` (PDE), status monitor. It runs only through Rosetta 2
  (installed 2026-12-26 08:25). macOS 27 is the last release with general
  Rosetta support (Apple developer news, 2026-09-01); macOS 28 will not run
  these binaries.
- The printer is host-based (`usb_CMD=PJL,HBP`) and does **not** support
  AirPrint / IPP Everywhere: its `_ipp._tcp` TXT has an empty `pdl=`, no URF,
  no `_ipps`, no `_uscan`; Brother's spec says AirPrint is not supported on
  this model. Driverless printing is not an option.
- Brother has no native print driver for macOS 27. Its "Full Software
  Package 1.0.0" (29/09/2026) is only a .NET setup app whose embedded
  `BrotherDrivers.pkg` installs Push Scan Tool + HTTP-over-USB bridge; it
  directs users to iPrint&Scan (PDF/image printing from the app, no system
  queue). Brother FAQ `faq00100873_000` says Apple-silicon Printer driver,
  Full Software Package and Push Scan Tool are scheduled for **September
  2027**.
- Scanning is already native: `Brother Scanner.app` ICA 4.0.3 is universal
  (arm64 + x86_64); ICA 4.1.0 is also universal and lists the DCP-1610W.
- [Owl-Maintain/brlaser](https://github.com/Owl-Maintain/brlaser) (GPL-2.0)
  has an explicit `DCP-1610W series` model entry, builds natively arm64 on this
  Mac (verified: 63 KB binary, links only system libs, emits valid PJL/HBP
  data), but stock brlaser only losslessly re-encodes 1-bit raster that macOS
  produced. Brother's driver instead requests 8-bit grayscale
  (`cupsBitsPerColor 8`) and halftones in its own filter ("Graphics Quality":
  `Brother` = Graphics, `Brother4` = Text).

## Goal

A native arm64 brlaser fork that prints from any macOS app through CUPS, with
text sharpness at least matching Brother's driver and approaching a 600 dpi
HP LaserJet-class result:

- Default **Text (sharp)** mode: 8-bit grayscale → horizontal unsharp → tone
  curve (gamma / dot-gain) → clean threshold, no dither.
- Optional **Graphics (smooth)** mode: tone curve + serpentine Floyd–Steinberg
  error diffusion.
- Brother's missing quality PJL settings exposed (Reduce Paper Curl, Improve
  Toner Fixing, media-type value mapping) plus existing ones (Toner Save,
  Density, MediaType, Paper size/source).

## Non-goals

- Color, automatic duplex, status monitor / toner UI, AirPrint, own PDF RIP,
  iPrint&Scan replacement, scanning changes, clean-room rewrite of brlaser.
- **Stretch, separate follow-up:** repair/enable 1200×600 HQ1200 mode if a
  ruler page proves geometry correct and it is visibly sharper. Not in this
  plan.

## Constraints

- macOS 27.4 arm64; Xcode CLT provides `clang++`, SDK `cups/raster.h`,
  `cups-config`, `ppdc`, `cupstestppd`. `cmake` not installed yet (Homebrew can
  install it).
- CUPS PPD filter must live under `/Library/Printers` with an absolute
  `*cupsFilter` path (`/Library/Printers/dcp1610w/Filter/rastertobrlaser`),
  be root:wheel, ad-hoc codesigned, and not quarantined. PPD goes to
  `/Library/Printers/PPDs/Contents/Resources/`.
- `sudo` requires the user's password. Installation is done by a script the
  user runs (`sudo tools/install-macos.sh`); no credentials are stored.
- Keep the existing `Brother_DCP_1610W_series` queue and Brother driver as
  fallback until the fork is validated. Experimental queue name:
  `DCP1610W_brlaser`, same `dnssd://Brother%20DCP-1610W%20series._pdl-datastream._tcp.local./?bidi`
  URI.
- GPL-2.0-or-later. No Brother code or data files are copied; Brother's
  filter is only run on synthetic rasters to observe/compare its output.
- The printer is currently unreachable from this Mac (ping fails). It must be
  powered on / awake for print and scan steps; scanning on this Mac is
  operator-assisted via Image Capture (no CLI scanner tool installed).

## Approaches considered

1. **Sharp-text 8-bit pipeline (chosen).** Take over the 1-bit conversion and
   tune it for text; 600×600 stays default so there is no geometry risk and
   full print speed.
2. **HQ1200-first** — finer horizontal strokes possible, but upstream's
   1200×600 mode has open geometry bugs (#38, #75, #97); deferred to a
   follow-up.
3. **Clone Brother's Text (Brother4) mode** by measuring its halftone from
   filter output — parity baseline only; used as reference, not the goal.

## Design

- **PPD (`brlaser.drv.in` → `ppdc` → `br1610.ppd`)**
  - Global Resolution choices request 8-bit grayscale:
    `/cupsBitsPerColor 8` (keep `/cupsColorSpace 3`, HWResolution as-is;
    default stays 600 dpi).
  - New options mapped to raster header integers:
    - `brlaserQuality` / "Print Mode": `TextSharp` (default) → `cupsInteger13 0`,
      `Graphics` → `cupsInteger13 1`.
    - `brlaserLessPaperCurl` / "Reduce Paper Curl": False default / True →
      `cupsInteger14 0/1`.
    - `brlaserFixIntensity` / "Improve Toner Fixing": False default / True →
      `cupsInteger15 0/1`.
  - Existing PageSize, InputSlot, MediaType, Toner save (`cupsInteger10`),
    Density (`cupsInteger11`), Resolution (`cupsInteger12`) options stay.
- **`src/halftone.{h,cc}` + `src/tuning.h`**
  - `row_converter(width_px, halftone_options)`: takes one 8-bit K row
    (0 = white … 255 = black) and returns a packed 1-bit MSB-first row
    (bit 1 = ink), `(width_px + 7) / 8` bytes, unused trailing bits 0.
  - Text mode: horizontal 3-tap unsharp on the gray row
    (`v + a * (v - (left + right) / 2)`, clamped 0..255), tone LUT
    `255 * (v/255)^gamma`, threshold `>= threshold` → ink; no dither.
  - Graphics mode: tone LUT, then serpentine Floyd–Steinberg error diffusion
    with per-row error buffers; `reset_page()` clears state.
  - Tunable defaults (`kTextSharpen`, `kTextGamma`, `kTextThreshold`,
    `kGraphicsGamma`) live in `src/tuning.h` and are calibrated from prints.
- **`src/main.cc`**
  - Accept 8-bit grayscale headers (`cupsBitsPerColor == 8`,
    `cupsBitsPerPixel == 8`, `cupsNumColors == 1`, `cupsColorSpace ==
    CUPS_CSPACE_K`, `cupsBytesPerLine >= cupsWidth`) and existing 1-bit
    headers (pass-through, unchanged behaviour). Reject others as before.
  - For 8-bit pages: build `halftone_options` from `cupsInteger13`
    (`1` → graphics, else text), construct a `row_converter` per page, wrap
    the row callback to convert raw rows into packed lines, call existing
    `job.encode_page(params, height, conv.output_bytes(), converted_next_line)`.
    Job/line/block encoding stays untouched.
- **PJL parity (`src/job.{h,cc}`, `src/main.cc`)**
  - `page_params` gains `less_paper_curl` and `fix_intensity` (compared in
    `operator==`), filled from `cupsInteger14` / `cupsInteger15`.
  - `write_page_header` adds `@PJL SET LESSPAPERCURL=ON|OFF`,
    `@PJL SET FIXINTENSITYUP=ON|OFF`, `@PJL SET TRANSFERLEVELUP=ON`,
    `@PJL TRANSFERLEVEL=0`.
  - `pjl_media_type()` maps raster media type to Brother's values measured
    from its filter: `Plain` → `REGULAR`, `Recycled` → `RECYCLED`, others
    pass through unchanged.
- **Build / install**
  - Build: cmake (`-DCUPS_FILTER_DIR=/Library/Printers/dcp1610w/Filter
    -DCUPS_PPD_DIR=/Library/Printers/PPDs/Contents/Resources`) runs `ppdc`
    and `macos-drv.cmake` automatically on macOS.
  - `tools/install-macos.sh` (run with sudo): install filter root:wheel 755,
    ad-hoc `codesign --force --sign -`, clear quarantine, install
    `Brother DCP-1610W brlaser.ppd` root:wheel 644 into the PPDs resources
    dir, `cupstestppd -q` it, `lpadmin` the `DCP1610W_brlaser` queue.
- **Tests**: lest unit tests `test/test_halftone.cc`, extended
  `test/test_job.cc`, and `test/test_8bit_e2e.sh` driving the built filter on
  generated CUPS rasters (8-bit and 1-bit), registered with ctest.
- **Calibration**: `tools/make-test-sheet.swift` renders an A4 PDF (6/7/8/9/10/12/14 pt
  sans + serif, bold, reversed, gray text, hairlines, ruler). Print through
  Brother queue, stock-brlaser queue and fork queue; scan at 1200 dpi on the
  DCP-1610W into `measurements/scans/`; record findings and tuning changes in
  `measurements/`.

## What's left to the builder

Exact signatures, test assertions, file paths and commands are in
`docs/superpowers/plans/2026-12-26-dcp1610w-sharp-text-driver.md`. Actual
calibration values (sharpen amount, gamma, threshold) and final media-type
mapping are determined from measured prints / Brother filter output during the
plan, not guessed here.
