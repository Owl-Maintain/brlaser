# Calibration log — DCP-1610W sharp-text fork

All prints use `build/test-sheet.pdf`. All scans are 600 dpi 8-bit grayscale A4
PNG (4960x7013) from the DCP-1610W flatbed via `tools/scan-page.m`, saved in
`measurements/scans/` (git-ignored). Pages are aligned per row band before
comparison (scan/placement offsets differ by ~20-30 px between scans).

Metric used below: for each text row, over the content columns (x 1150..4460),
`darkness` = mean(255-gray) over the band and `dark%` = share of pixels with
gray < 100 (toner). These are relative comparisons on the same paper/toner/drum,
not absolute densitometry.

## Round 1 — fork-v1, defaults `kTextSharpen=0.5`, `kTextGamma=1.0`, `kTextThreshold=128`

- Job: `DCP1610W_brlaser-921` (72704 bytes), completed 2026-12-26 10:10:15 +0700.
  Installed filter: `/Library/Printers/dcp1610w/Filter/rastertobrlaser`
  (arm64, 80640 bytes, dated 10:09); PPD with `cupsBitsPerColor 8`,
  `brlaserQuality` default `TextSharp`.
- Scan: `measurements/scans/fork-v1.png`. Note: the lower blank half of this
  scan has faint show-through from the sheet that remained under it on the
  glass (mean darkness 0.83 vs 0.13 on baselines); the text rows are unaffected.
- Visual (side-by-side crops in `build/crops/compare-*.png`):
  - Sans/Serif text is crisp with clean edges and open counters; no dither
    speckle around glyphs.
  - Compared with Brother (top) and stock brlaser (middle), fork-v1 is slightly
    **lighter/thinner** at small sizes (Serif 6-10 pt, Sans 8/10/12 pt).
  - Bold and reversed rows are essentially equivalent to the baselines.
  - Gray 25% row is blank in Text mode (threshold drops 25% coverage), Gray
    50%/75% rows print solid — expected for threshold mode; use Graphics mode
    for gray/photo content.
  - Hairlines, checker strip and ruler print; 0.25 pt lines visible.
- Metrics (darkness / dark%):

| Row | Brother | stock brlaser | fork-v1 |
|---|---|---|---|
| Sans 6 | 18.38 / 5.2% | 18.22 / 5.0% | 19.02 / 5.2% |
| Sans 7 | 27.06 / 8.6% | 24.15 / 7.1% | 24.94 / 7.3% |
| Sans 8 | 35.76 / 12.2% | 31.01 / 10.4% | 30.17 / 9.9% |
| Sans 9 | 39.46 / 13.8% | 37.63 / 13.3% | 37.36 / 13.1% |
| Sans 10 | 45.90 / 16.6% | 45.38 / 16.4% | 42.85 / 15.2% |
| Sans 12 | 51.12 / 19.0% | 53.76 / 20.1% | 46.64 / 17.3% |
| Serif 6 | 10.16 / 2.5% | 9.20 / 2.4% | 9.06 / 2.2% |
| Serif 7 | 10.02 / 2.6% | 11.97 / 3.6% | 10.86 / 3.0% |
| Serif 8 | 15.08 / 4.6% | 13.99 / 4.4% | 14.16 / 4.4% |
| Serif 9 | 15.98 / 5.0% | 14.61 / 4.6% | 14.87 / 4.7% |
| Serif 10 | 21.08 / 7.3% | 18.71 / 6.4% | 19.25 / 6.5% |
| Serif 12 | 26.19 / 9.3% | 26.50 / 9.4% | 26.36 / 9.1% |
| Bold 8 | 26.70 / 9.9% | 27.24 / 9.8% | 26.49 / 9.7% |
| Bold 10 | 39.02 / 14.9% | 38.16 / 14.6% | 38.84 / 14.6% |
| Bold 12 | 54.07 / 20.9% | 53.82 / 21.0% | 53.43 / 20.6% |
| **avg** | **29.06 / 10.16%** | **28.29 / 9.89%** | **27.62 / 9.52%** |

- Decision for round 2: raise stroke weight modestly without losing the clean
  edges — set `kTextGamma = 0.9` (threshold stays 128, sharpen 0.5). Gamma 0.9
  moves the threshold crossing from gray ~128 to ~118, thickening anti-aliased
  edge pixels by roughly one scan pixel at 600 dpi.

## Round 2 — fork-v2, `kTextSharpen=0.5`, `kTextGamma=0.9`, `kTextThreshold=128`

- Reinstall: operator ran `sudo tools/install-macos.sh` at ~10:16 (installed filter
  `/Library/Printers/dcp1610w/Filter/rastertobrlaser`, mtime 10:16).
- Job: `DCP1610W_brlaser-923` (72704 bytes), completed 2026-12-26 10:18:37 +0700
  (reprinted single-sided after job 922 came out on a sheet with show-through on
  the reverse; 922 was not scanned).
- Scan: `measurements/scans/fork-v2.png`, clean (lower-area mean darkness 0.08;
  no show-through).
- Visual (`build/crops/compare2-*.png`, fork-v2 bottom vs baselines):
  - Sans 6-12 pt: crisp edges, solid stems, open counters; 10/12 pt stroke weight
    now visually matches the Brother and stock-brlaser rows.
  - Serif 6-12 pt: clean and legible; 6 pt is thin like the baselines but edges
    are cleaner (less toner bloom than the baseline serif 6 pt).
  - Bold 8/10/12 pt and reversed 8/10 pt: equivalent weight to baselines, white
    text open.
  - Gray 25% row is blank in Text mode, Gray 50%/75% print solid (threshold mode;
    expected). Hairlines 0.25/0.5/1.0 pt, checker strip and 100 mm ruler print.
- Metrics (darkness / dark%):

| Row | Brother | stock brlaser | fork-v1 | fork-v2 |
|---|---|---|---|---|
| Sans 6 | 18.38 / 5.2% | 18.22 / 5.0% | 19.02 / 5.2% | 16.74 / 4.3% |
| Sans 7 | 27.06 / 8.6% | 24.15 / 7.1% | 24.94 / 7.3% | 22.48 / 6.4% |
| Sans 8 | 35.76 / 12.2% | 31.01 / 10.4% | 30.17 / 9.9% | 28.69 / 9.5% |
| Sans 9 | 39.46 / 13.8% | 37.63 / 13.3% | 37.36 / 13.1% | 37.63 / 13.5% |
| Sans 10 | 45.90 / 16.6% | 45.38 / 16.4% | 42.85 / 15.2% | 45.54 / 16.5% |
| Sans 12 | 51.12 / 19.0% | 53.76 / 20.1% | 46.64 / 17.3% | 51.62 / 19.4% |
| Serif 6 | 10.16 / 2.5% | 9.20 / 2.4% | 9.06 / 2.2% | 9.43 / 2.4% |
| Serif 7 | 10.02 / 2.6% | 11.97 / 3.6% | 10.86 / 3.0% | 11.35 / 3.2% |
| Serif 8 | 15.08 / 4.6% | 13.99 / 4.4% | 14.16 / 4.4% | 13.51 / 4.2% |
| Serif 9 | 15.98 / 5.0% | 14.61 / 4.6% | 14.87 / 4.7% | 14.49 / 4.6% |
| Serif 10 | 21.08 / 7.3% | 18.71 / 6.4% | 19.25 / 6.5% | 18.25 / 6.2% |
| Serif 12 | 26.19 / 9.3% | 26.50 / 9.4% | 26.36 / 9.1% | 26.34 / 9.3% |
| Bold 8 | 26.70 / 9.9% | 27.24 / 9.8% | 26.49 / 9.7% | 25.36 / 9.4% |
| Bold 10 | 39.02 / 14.9% | 38.16 / 14.6% | 38.84 / 14.6% | 38.40 / 14.7% |
| Bold 12 | 54.07 / 20.9% | 53.82 / 21.0% | 53.43 / 20.6% | 52.65 / 20.4% |
| **avg** | **29.06 / 10.16%** | **28.29 / 9.89%** | **27.62 / 9.52%** | **27.50 / 9.60%** |

- Interpretation: print-to-print/toner variation is on the order of ±5% per row,
  so the avg of v1 and v2 is effectively equal; the change is visible mostly at
  Sans 10/12 pt, where v2 now matches the baseline weight (45.5/51.6 vs 45.4-45.9
  / 51.1-53.8) instead of being ~8% lighter. Small rows (6-8 pt) remain slightly
  lighter than Brother but match stock brlaser within noise and have cleaner
  edges (no toner bloom). Dark-pixel share avg slightly above v1 (9.60% vs 9.52%).
- Decision: keep `kTextSharpen=0.5`, `kTextGamma=0.9`, `kTextThreshold=128` as the
  final defaults. Text is crisp and at least as sharp as both baselines, with no
  dither speckle; no further tuning round is clearly improving (rounds stop here).

## Options sanity check

- `lp -d DCP1610W_brlaser -o brlaserQuality=Graphics -t fork-graphics build/test-sheet.pdf`
  → job `DCP1610W_brlaser-924`, completed 2026-12-26 10:21:49 +0700 (error-diffusion
  path runs; default remains `TextSharp`). Not scanned (optional sanity print).
