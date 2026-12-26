# DCP-1610W Sharp-Text Driver Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fork Owl-Maintain/brlaser into a native arm64 CUPS driver for the Brother DCP-1610W whose default mode produces sharper text than stock brlaser (8-bit grayscale input, unsharp + tone curve + clean threshold), with Brother's quality PJL options, installed as queue `DCP1610W_brlaser`.

**Architecture:** PPD asks CUPS for 8-bit grayscale; `row_converter` in the filter converts each row to packed 1-bit (text: unsharp + gamma LUT + threshold; graphics: error diffusion); existing `job`/`line`/`block` encoder, PJL writer extended for quality settings, and the existing CUPS install path are reused. Calibration against printed/scanned test sheets sets the tuning defaults.

**Tech Stack:** C++11, CUPS raster API, CMake + ctest, lest test framework (vendored in `test/`), `ppdc`, bash, Swift (CoreGraphics test-sheet generator).

**Spec:** `docs/superpowers/specs/2026-12-26-dcp1610w-sharp-text-driver-design.md`

**Repo / branch:** `/Users/tiggr/Projects/dcp1610w-driver`, branch `sharp-text` (fork of Owl-Maintain/brlaser master `edf2770`).

## Global Constraints

- macOS 27.4 arm64; build must produce an arm64-only `rastertobrlaser` linking only system libs.
- GPL-2.0-or-later. Never copy Brother code/tables; only compare against output of Brother's installed filter on synthetic rasters.
- Existing queue `Brother_DCP_1610W_series` and Brother driver stay untouched as fallback.
- New files go only under `/Library/Printers/dcp1610w/Filter` and the PPD file `Brother DCP-1610W brlaser.ppd` in `/Library/Printers/PPDs/Contents/Resources`; queue `DCP1610W_brlaser` uses URI `dnssd://Brother%20DCP-1610W%20series._pdl-datastream._tcp.local./?bidi`.
- System install needs `sudo`; user runs `sudo tools/install-macos.sh` themselves (agent never stores/asks for the password).
- Printer must be powered/awake for print steps; operator scans prints with Image Capture at 1200 dpi.
- Keep `measurements/` notes factual: only record results actually observed from a job/scan.

## Review Focus

1. **macOS hands the filter 1-bit despite the 8-bit PPD request** → filter must print through the existing 1-bit path without error (test in Task 4 e2e).
2. **Widths not a multiple of 8 / padding bits** → trailing bits in the last byte must be 0 (no stray ink); output size `(width+7)/8` (Task 3).
3. **Multi-page / mode changes and error-diffusion state** → converter state must be fresh per page (`reset_page` test Task 3; converter constructed per page in Task 4).
4. **Extreme tones and clamping** → white rows become all-zero bits (blank-line sentinel), black rows stay all ink, unsharp clamps to 0..255 (Task 3).
5. **Truncated / cancelled raster** → filter exits without crashing (exit code < 128) (Task 4 e2e).

---

### Task 1: Test sheet and Brother-driver baseline print

**Files:**
- Create: `tools/make-test-sheet.swift`, `tools/build-test-sheet.sh`, `measurements/baseline.md`
- Generated (untracked): `build/test-sheet.pdf`, `build/test-sheet.png`, `measurements/scans/baseline-brother.png`

**Interfaces:**
- Produces: `build/test-sheet.pdf` (A4, 1 page) reused by all later print steps.

- [ ] **Step 1: Write `tools/make-test-sheet.swift`**
  - Uses CoreGraphics + CoreText (no third-party packages); usage `swift tools/make-test-sheet.swift <out.pdf>`; A4 (595×842 pt), 36 pt margins, white background, black text.
  - Content, top to bottom, each row labelled in 6 pt Helvetica: "Sans 6/7/8/9/10/12 pt" (Helvetica regular) with pangram "The quick brown fox jumps over the lazy dog 0123456789"; same sizes in Times New Roman serif; bold Helvetica 8/10/12; reversed white-on-black 8/10 pt; gray text 25%/50%/75% at 10 pt; horizontal and vertical hairlines at 0.25/0.5/1.0 pt; a 1-px checker strip; a 100 mm ruler with 1 mm ticks labelled "100 mm".
- [ ] **Step 2: Write `tools/build-test-sheet.sh`**
  - `set -euo pipefail`, resolves repo root, `mkdir -p build`, runs `swift tools/make-test-sheet.swift build/test-sheet.pdf`, then checks `head -c 5 build/test-sheet.pdf` is `%PDF-` and the file is > 10 KB.
- [ ] **Step 3: Run it**

Run: `bash tools/build-test-sheet.sh && sips -s format png build/test-sheet.pdf --out build/test-sheet.png`
Expected: exit 0; `build/test-sheet.pdf` starts `%PDF-`; PNG exists and is non-empty.

- [ ] **Step 4: Print baseline through Brother's queue (operator: printer on)**
  - Confirm printer reachable (`ping -c1 -W1000 192.168.200.51`) or ask operator to power it on.
  - Run: `lp -d Brother_DCP_1610W_series -t baseline-brother build/test-sheet.pdf`
  - Verify: a new completed entry for `Brother_DCP_1610W_series` appears in `lpstat -W completed -o | head -3` after the current time and `lpstat -p Brother_DCP_1610W_series` is not stopped; check `tail -20 /var/log/cups/error_log` (or `/private/var/log/cups/error_log`) has no `badarch`/filter error for the job.
- [ ] **Step 5: Operator scans the page**
  - Scan the printed page at 1200 dpi flatbed with Image Capture (or Brother iPrint&Scan), save as `measurements/scans/baseline-brother.png`. Verify the file exists and width ≥ 4000 px (`sips -g pixelWidth ...`).
- [ ] **Step 6: Write `measurements/baseline.md`**
  - Record date, job id, queue, and what is observed on the print/scan for the Brother driver (sharpness at 6–10 pt, bold/reversed, gray text, hairlines). No invented observations; if operator gives feedback, quote it.
- [ ] **Step 7: Commit**

```bash
git add tools/make-test-sheet.swift tools/build-test-sheet.sh measurements/baseline.md
git commit -m "tools: add test sheet and record Brother-driver baseline print"
```

---

### Task 2: Native arm64 build, install script, stock-brlaser queue

**Files:**
- Create: `tools/install-macos.sh`
- Modify: `measurements/baseline.md` (append stock-brlaser section)
- Generated (untracked): `build/` (CMake build tree, `build/rastertobrlaser`, `build/ppd/br1610.ppd`)

**Interfaces:**
- Produces: `tools/install-macos.sh` (installs `build/rastertobrlaser`, `build/ppd/br1610.ppd`, creates/refreshes queue `DCP1610W_brlaser`); checks `build/rastertobrlaser` is arm64, PPD filter path `/Library/Printers/dcp1610w/Filter/rastertobrlaser`.

- [ ] **Step 1: Install CMake**
  - `brew install cmake` then `cmake --version` (≥ 3.10).
- [ ] **Step 2: Configure, build, test stock**
  - `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCUPS_FILTER_DIR=/Library/Printers/dcp1610w/Filter -DCUPS_PPD_DIR=/Library/Printers/PPDs/Contents/Resources`
  - `cmake --build build`
  - `ctest --test-dir build --output-on-failure` → 4/4 pass.
  - `lipo -archs build/rastertobrlaser` → `arm64`.
  - `grep -n 'cupsFilter' build/ppd/br1610.ppd` → contains `application/vnd.cups-raster 33 /Library/Printers/dcp1610w/Filter/rastertobrlaser`.
- [ ] **Step 3: Write `tools/install-macos.sh`**

```bash
#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FILTER="$ROOT/build/rastertobrlaser"
PPD="$ROOT/build/ppd/br1610.ppd"
DEST_DIR=/Library/Printers/dcp1610w/Filter
DEST_FILTER="$DEST_DIR/rastertobrlaser"
DEST_PPD="/Library/Printers/PPDs/Contents/Resources/Brother DCP-1610W brlaser.ppd"
QUEUE=DCP1610W_brlaser
URI='dnssd://Brother%20DCP-1610W%20series._pdl-datastream._tcp.local./?bidi'

[ "$(id -u)" = "0" ] || { echo "run with sudo: sudo tools/install-macos.sh" >&2; exit 1; }
[ -x "$FILTER" ] || { echo "missing $FILTER (run cmake --build build first)" >&2; exit 1; }
[ -f "$PPD" ] || { echo "missing $PPD (run cmake --build build first)" >&2; exit 1; }
grep -q "33 /Library/Printers/dcp1610w/Filter/rastertobrlaser" "$PPD" || {
  echo "PPD cupsFilter path is not /Library/Printers/dcp1610w/Filter/rastertobrlaser; reconfigure with -DCUPS_FILTER_DIR=/Library/Printers/dcp1610w/Filter" >&2; exit 1; }

install -d -o root -g wheel -m 755 "$DEST_DIR"
install -o root -g wheel -m 755 "$FILTER" "$DEST_FILTER"
codesign --force --sign - "$DEST_FILTER"
xattr -d com.apple.quarantine "$DEST_FILTER" 2>/dev/null || true
install -o root -g wheel -m 644 "$PPD" "$DEST_PPD"
cupstestppd -q "$DEST_PPD"
lpadmin -p "$QUEUE" -E -v "$URI" -P "$DEST_PPD" -D "Brother DCP-1610W (brlaser)" -o printer-is-shared=false
lpstat -p "$QUEUE"
```

- [ ] **Step 4: Verify script syntax and operator install**

Run: `bash -n tools/install-macos.sh`
Expected: exit 0.
Then ask the operator to run `sudo tools/install-macos.sh` (needs their password).
Verify: `lpoptions -p DCP1610W_brlaser -l` lists PageSize/Resolution/InputSlot/MediaType/brlaserEconomode/brlaserDensityAdjust; `lpstat -p DCP1610W_brlaser` shows idle/enabled; `file /Library/Printers/dcp1610w/Filter/rastertobrlaser` shows `arm64`.
- [ ] **Step 5: Print stock-brlaser baseline**
  - `lp -d DCP1610W_brlaser -t baseline-stock-brlaser build/test-sheet.pdf`; wait for completion; check `lpstat -W completed -o | head -3` and `/private/var/log/cups/error_log` for filter errors.
  - Operator scans → `measurements/scans/baseline-stock-brlaser.png` (verify width ≥ 4000 px).
  - Append stock-brlaser observations to `measurements/baseline.md`.
- [ ] **Step 6: Commit**

```bash
git add tools/install-macos.sh measurements/baseline.md
git commit -m "macos: add install script and stock-brlaser baseline queue"
```

---

### Task 3: Halftone row converter (text + graphics) with unit tests

**Files:**
- Create: `src/tuning.h`, `src/halftone.h`, `src/halftone.cc`, `test/test_halftone.cc`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Produces (used by Task 4):
  - `enum class halftone_mode : uint8_t { text_sharp = 0, graphics = 1 };`
  - `struct halftone_options { halftone_mode mode; double sharpen_amount; double gamma; unsigned threshold; static halftone_options text_default(); static halftone_options graphics_default(); };`
  - `class row_converter { public: row_converter(unsigned width_px, const halftone_options &options); const std::vector<uint8_t> &convert(const uint8_t *gray_row); void reset_page(); unsigned output_bytes() const; };`
  - `tuning` namespace constants in `src/tuning.h`: `kTextSharpen`, `kTextGamma`, `kTextThreshold`, `kGraphicsGamma` (initial values 0.5, 1.0, 128, 1.0).

- [ ] **Step 1: Write failing tests `test/test_halftone.cc`** (lest style like `test/test_line.cc`)
  - "white 8-bit row converts to all-zero bits": width 16, `text_default()`, 16 zeros → vector of 2 zero bytes.
  - "black 8-bit row converts to all-ones bits": width 16, all 255 → `{0xFF, 0xFF}`.
  - "text threshold is 128 with neutral tone curve": options `{text_sharp, sharpen_amount=0, gamma=1.0, threshold=128}`; row of 16 × 127 → `{0x00,0x00}`; row of 16 × 128 → `{0xFF,0xFF}`.
  - "tone curve gamma lightens midtones": row of 8 × 160, sharpen 0: gamma 1.0 → `{0xFF}`; gamma 1.5 → `{0x00}`. Row of 8 × 100, sharpen 0: gamma 1.0 → `{0x00}`; gamma 0.7 → `{0xFF}`.
  - "unsharp crispens edge pixels": row `{0,120,0,0,0,0,0,0}`, threshold 128, gamma 1.0: sharpen 0.0 → `{0x00}`; sharpen 0.5 → `{0x40}` (pixel 1: 120 + 0.5×(120−0) = 180).
  - "trailing padding bits are zero": width 5, all 255 → `{0xF8}`.
  - "graphics error diffusion keeps average density": `graphics_default()` (gamma 1.0), width 64, 32 rows of 128 → black bit count in [922, 1126] (45–55% of 2048); white rows → all zero, black rows → all ones.
  - "reset_page clears diffusion state": with `graphics_default()`, convert a 64-byte row of 128, call `reset_page()`, convert same row again → equals output of the very first convert.
  - "A4-width row works": width 4960, `text_default()`, zeros → 620 zero bytes.
- [ ] **Step 2: Register test target in `CMakeLists.txt` and run to see failure**
  - Add `add_executable(test_halftone test/test_halftone.cc src/halftone.cc)` and `add_test(test_halftone test_halftone)` next to the existing tests; add `test_halftone` to the `check` target's `add_dependencies`.
  - Run: `cmake --build build --target test_halftone` → fails (missing `halftone.h`).
- [ ] **Step 3: Implement `src/tuning.h`, `src/halftone.h`, `src/halftone.cc`**
  - LUT: `lut[v] = clamp(round(255 * pow(v/255.0, gamma)))`, 0..255; gamma ≤ 0 treated as 1.0.
  - Text path: apply horizontal unsharp on raw gray (edge pixels use duplicated neighbor: left = x>0 ? v[x-1] : v[0], right = x+1<width ? v[x+1] : v[width-1]); clamp to 0..255; LUT; `>= threshold` → ink bit.
  - Graphics path: LUT row then serpentine Floyd–Steinberg: error buffers `cur_err[width+2]`, `next_err[width+2]`, clamp accumulated value to 0..255; output black if value ≥ 128; error = value − (black ? 255 : 0); distribute 7/16 right (next x in direction), 3/16 down-left, 5/16 down, 1/16 down-right; reverse direction each row; reset buffers on `reset_page()`.
  - Pack bits MSB-first: bit `7 - (x & 7)` in byte `x >> 3`.
- [ ] **Step 4: Run tests**

Run: `cmake --build build && ctest --test-dir build --output-on-failure`
Expected: all tests pass (4 existing + `test_halftone`).
- [ ] **Step 5: Commit**

```bash
git add src/tuning.h src/halftone.h src/halftone.cc test/test_halftone.cc CMakeLists.txt
git commit -m "filter: add 8-bit grayscale row converter with sharp text and diffusion modes"
```

---

### Task 4: 8-bit filter path, PPD options, end-to-end test

**Files:**
- Modify: `src/main.cc`, `brlaser.drv.in`, `CMakeLists.txt`
- Create: `test/mkrast8.c`, `test/test_8bit_e2e.sh`

**Interfaces:**
- Consumes: `row_converter`, `halftone_options` from Task 3.
- Produces: `halftone_options options_from_header(const cups_page_header2_t &header)` in `main.cc` (anonymous namespace): `header.cupsInteger[13] == 1` → `graphics_default()`, else `text_default()`.
- `test/mkrast8.c`: CLI `mkrast8 <out.raster> <width> <height> <gray 0-255> [bits=8]`; writes a 600 dpi CUPS raster, MediaType "Plain", single page, uniform gray (for `bits=1` writes packed 1-bit rows with gray ≥ 128 → ink).
- PPD: global Resolution choices use `/cupsBitsPerColor 8`; new options `brlaserQuality` (default `TextSharp` → cupsInteger13 0; `Graphics` → 1), `brlaserLessPaperCurl` (default False → cupsInteger14 0; True → 1), `brlaserFixIntensity` (default False → cupsInteger15 0; True → 1).

- [ ] **Step 1: Add `test/mkrast8.c` and `test/test_8bit_e2e.sh`; wire into CMake**
  - CMake: `add_executable(mkrast8 test/mkrast8.c)`, `target_link_libraries(mkrast8 ${CUPS_LIBS})`; add ctest `test_8bit_e2e` running `bash ${CMAKE_SOURCE_DIR}/test/test_8bit_e2e.sh $<TARGET_FILE:rastertobrlaser> $<TARGET_FILE:mkrast8> ${CMAKE_BINARY_DIR}`, and add it to `check` dependencies.
  - Script assertions:
    1. 8-bit: `mkrast8 gray8.raster 64 16 128 8`; run `"$filter" 1 tester job 1 "brlaserQuality=TextSharp" gray8.raster > out8.prn 2> err8`; expect exit 0, `grep -q 'PAGE: 1 1' err8`, `grep -aq '@PJL SET RESOLUTION = 600' out8.prn`, file size > 300 bytes, and first 128 bytes zero.
    2. 1-bit pass-through: `mkrast8 bw.raster 64 16 128 1`; run filter with same args → exit 0, `grep -q 'PAGE: 1 1' err1`, output > 300 bytes.
    3. All-white 8-bit page: `mkrast8 white.raster 64 16 0 8`; filter exits 0, stderr has `PAGE: 1 1`.
    4. Truncated input: `head -c 1850 gray8.raster | "$filter" 1 tester job 1 ""` → exit code < 128 (no crash); output not required.
- [ ] **Step 2: Run e2e test to see it fail**

Run: `cmake --build build && ctest --test-dir build -R test_8bit_e2e --output-on-failure`
Expected: FAIL on case 1 (filter prints `Bogus raster data` / exits 1 on 8-bit input).
- [ ] **Step 3: Implement 8-bit path in `src/main.cc`**
  - Accept 1-bit as before. Accept 8-bit when `cupsBitsPerColor == 8 && cupsBitsPerPixel == 8 && cupsNumColors == 1 && cupsColorSpace == CUPS_CSPACE_K && cupsBytesPerLine >= cupsWidth`; reject otherwise with existing "Bogus raster data" message.
  - For 8-bit: `row_converter conv(header.cupsWidth, options_from_header(header));` read raw rows via `cupsRasterReadPixels(ras, raw.data(), header.cupsBytesPerLine)`; convert; copy packed row into the job callback's buffer; call `job.encode_page(params, header.cupsHeight, conv.output_bytes(), wrapped_callback)`.
- [ ] **Step 4: Update `brlaser.drv.in`**
  - Change the two active global Resolution choices to `/cupsBitsPerColor 8` (leave commented lines and model-specific blocks unchanged).
  - Add the three options above next to `brlaserEconomode`/`brlaserDensityAdjust`, matching existing PPD option syntax (`Option "brlaserQuality/Print Mode" PickOne AnySetup 10`, choices with `*Choice` default).
- [ ] **Step 5: Build, run tests, validate PPD**

Run: `cmake --build build && ctest --test-dir build --output-on-failure`
Expected: all pass.
Run: `grep -E 'cupsBitsPerColor 8|cupsInteger13|cupsInteger14|cupsInteger15|DefaultbrlaserQuality|DefaultbrlaserLessPaperCurl|DefaultbrlaserFixIntensity' build/ppd/br1610.ppd`
Expected: matches for 600dpi/1200x600dpi choices with 8 bits and all three new options/defaults.
Run: `cupstestppd -W filters build/ppd/br1610.ppd` → PASS.
- [ ] **Step 6: Commit**

```bash
git add src/main.cc brlaser.drv.in CMakeLists.txt test/mkrast8.c test/test_8bit_e2e.sh
git commit -m "filter: accept 8-bit grayscale raster and expose print mode options"
```

---

### Task 5: PJL quality parity

**Files:**
- Modify: `src/job.h`, `src/job.cc`, `src/main.cc`, `test/test_job.cc`

**Interfaces:**
- `page_params` gains `bool less_paper_curl; bool fix_intensity;` (both compared in `operator==`); `build_page_params` in `main.cc` sets them from `header.cupsInteger[14] != 0` and `header.cupsInteger[15] != 0`.
- `std::string pjl_media_type(const std::string &media_type)` in `job.h`/`job.cc`: case-insensitive `"plain"` → `"REGULAR"`, `"recycled"` → `"RECYCLED"`, else returns input unchanged (matches measured Brother filter output: Plain → REGULAR, Recycled → RECYCLED).

- [ ] **Step 1: Write failing tests in `test/test_job.cc`** (use `tempfile`; drive `job::encode_page` with a static one-line `nextline` callback returning a zero line; params from a helper with all fields initialized)
  - "PJL reports quality settings defaults": output contains `@PJL SET LESSPAPERCURL=OFF`, `@PJL SET FIXINTENSITYUP=OFF`, `@PJL SET TRANSFERLEVELUP=ON`, `@PJL TRANSFERLEVEL=0`, `@PJL SET MEDIATYPE=REGULAR`, `@PJL SET ECONOMODE = OFF`.
  - "PJL reports enabled improvement settings": `less_paper_curl = true`, `fix_intensity = true` → output contains `@PJL SET LESSPAPERCURL=ON` and `@PJL SET FIXINTENSITYUP=ON`.
  - "page_params equality includes new fields": params differing only in `less_paper_curl` are not equal; same for `fix_intensity`.
  - "pjl_media_type maps Brother names": `pjl_media_type("Plain") == "REGULAR"`, `pjl_media_type("Recycled") == "RECYCLED"`, `pjl_media_type("THIN") == "THIN"`.
- [ ] **Step 2: Run tests to see failure** (`cmake --build build --target test_job` → compile fails on missing fields/function).
- [ ] **Step 3: Implement**
  - `src/job.h`: add fields + `pjl_media_type` declaration.
  - `src/job.cc`: extend `operator==`; in `write_page_header` after ECONOMODE emit the four new PJL lines and use `pjl_media_type(page_params_.mediatype)` for the MEDIATYPE line (`@PJL SET MEDIATYPE=%s`).
  - `src/main.cc`: set the two fields in `build_page_params`.
- [ ] **Step 4: Run all tests** (`cmake --build build && ctest --test-dir build --output-on-failure` → all pass).
- [ ] **Step 5: Commit**

```bash
git add src/job.h src/job.cc src/main.cc test/test_job.cc
git commit -m "pjl: expose Brother quality settings and media type mapping"
```

---

### Task 6: Install fork, print and calibrate against baselines

**Files:**
- Modify: `src/tuning.h` (calibrated defaults), `measurements/calibration.md`
- Generated: `measurements/scans/fork-v1.png`, `fork-v2.png`, …

**Interfaces:**
- Consumes: `sudo tools/install-macos.sh`, `build/test-sheet.pdf`, baseline scans from Tasks 1–2.

- [ ] **Step 1: Install fork** — build (`cmake --build build && ctest --test-dir build --output-on-failure`), operator runs `sudo tools/install-macos.sh`; verify `lpoptions -p DCP1610W_brlaser -l` now lists `brlaserQuality` (default `TextSharp`), `brlaserLessPaperCurl`, `brlaserFixIntensity`, and `Resolution` choices; `lpstat -p DCP1610W_brlaser` not stopped.
- [ ] **Step 2: Round 1 print/scan** — `lp -d DCP1610W_brlaser -t fork-v1 build/test-sheet.pdf`; verify completed + no errors in error_log; operator scans → `measurements/scans/fork-v1.png`.
- [ ] **Step 3: Compare and tune** — write `measurements/calibration.md` with round 1: tuning constants used, observed sharpness vs `baseline-brother.png`/`baseline-stock-brlaser.png` at 6–10 pt, bold/reversed, gray text, hairlines; if text is too light/thin (or too heavy/blocked), adjust `kTextGamma` (higher = lighter), `kTextThreshold`, `kTextSharpen`; rebuild, operator reinstalls, print `fork-v2`, scan, record round 2. Maximum two tuning rounds unless clearly still improving; record all numbers and the reason for the chosen defaults.
- [ ] **Step 4: Verify options work on the queue** — print test sheet with `-o brlaserQuality=Graphics` as `fork-graphics` (optional sanity print) and confirm job completes; do not change default away from TextSharp.
- [ ] **Step 5: Commit**

```bash
git add src/tuning.h measurements/calibration.md
git commit -m "tuning: calibrate sharp-text defaults against scanned test sheets"
```

---

### Task 7: README and final verification

**Files:**
- Modify: `README.md` (fork section at top)

**Interfaces:**
- Produces: user-facing instructions and limitations for the fork.

- [ ] **Step 1: Add README section** — what this fork is (DCP-1610W arm64 sharp-text driver), build (`brew install cmake`, cmake configure/build with `-DCUPS_FILTER_DIR=/Library/Printers/dcp1610w/Filter -DCUPS_PPD_DIR=/Library/Printers/PPDs/Contents/Resources`, `ctest`), install (`sudo tools/install-macos.sh`, queue `DCP1610W_brlaser`), options (Text sharp default / Graphics smooth, Resolution, Toner save, Density, Media Type, Reduce Paper Curl, Improve Toner Fixing), calibration note + `measurements/`, limitations (no toner/status reporting, manual duplex only, no AirPrint, HQ1200 not included, GPL-2.0 source requirement), keep existing queue as fallback.
- [ ] **Step 2: Final verification**
  - `cmake --build build && ctest --test-dir build --output-on-failure` → all pass.
  - `cupstestppd -q "/Library/Printers/PPDs/Contents/Resources/Brother DCP-1610W brlaser.ppd"` → exit 0.
  - Smoke print: `lp -d DCP1610W_brlaser -t fork-smoke build/test-sheet.pdf` completes; `git status --short` clean after commit.
- [ ] **Step 3: Commit**

```bash
git add README.md
git commit -m "docs: document DCP-1610W sharp-text fork usage"
```

---

## Out of scope / follow-up

- **HQ1200 (1200×600)** geometry validation/fix (upstream #38, #75, #97) — only after Task 7, as a separate plan, if fork text is good and HQ looks worthwhile.
- Toner/status reporting command filter; skip-blank-page option; printer-independent installs.
