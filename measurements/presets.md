# Print presets validation and dot-gain calibration — DCP-1610W

All jobs on queue `DCP1610W_brlaser` (filter build at commit 40aa296 + tuning
change below; PPD with the new presets). Scans 600 dpi A4 PNG via
`./build/scan-page <out> 600`, stored in `measurements/scans/` (git-ignored).

## SmoothGradients dot-gain calibration

Sheets: `build/ramp-sheet.pdf` (21 uniform patches, 0%..100% in 5% steps;
`tools/make-ramp-sheet.swift`). Measurement/fit: `tools/fit_dotgain.py` samples
the central area of each patch (the printed/scanned content is shifted by
~8 pt relative to the PDF grid, so edges are avoided), normalises darkness
between the 0% and 100% patches, prints the table and fits a replacement gamma
by minimising `sum (predicted - target)^2` (grid 0.80..2.00 step 0.01; pairs
from the print's own gamma: screen coverage `s_i = p_i^gamma_used`, measured
darkness `m_i`; prediction interpolates `m` at `p_i^gamma_new`). When the
optional `gamma_used` argument is omitted the script reads `kSmoothGamma` from
`src/tuning.h` (so on the final tree the default is 1.40; pass the value
explicitly when fitting an older scan).

### Round 1 — initial `kSmoothGamma = 1.30`

- Job `DCP1610W_brlaser-928` (`-o brlaserQuality=SmoothGradients -t ramp-g13`,
  completed 11:32:48) printed on a sheet with show-through; scan
  `ramp-g13.png` was not used for fitting.
- Reprint job `DCP1610W_brlaser-929` (`-t ramp-g13r`, 11:35:49), single-sided,
  scan `ramp-g13r.png`:

| target | measured | target | measured | target | measured |
|---|---|---|---|---|---|
| 0% | 0.0% | 35% | 36.5% | 70% | 84.0% |
| 5% | 1.0% | 40% | 45.8% | 75% | 84.5% |
| 10% | 5.0% | 45% | 42.9% | 80% | 96.4% |
| 15% | 2.7% | 50% | 56.9% | 85% | 97.5% |
| 20% | 14.9% | 55% | 67.3% | 90% | 93.6% |
| 25% | 24.3% | 60% | 61.9% | 95% | 100.0% |
| 30% | 19.2% | 65% | 78.8% | 100% | 100.0% |

- `mean_abs_error_10_90 = 7.89` points; `suggested_gamma = 1.40`.
- Observation: the left column of patches reads ~8-10 points lighter than the
  middle/right columns for the same nominal gray (spatial density variation of
  the printer/scan); shadows are strongly compressed (80% target prints ~96%).
  Light 5%-15% patches print lighter than nominal (highlights slightly
  washed out).

### Round 2 — `kSmoothGamma = 1.40` (applied in `src/tuning.h`)

- Job `DCP1610W_brlaser-930` (`-t ramp-g14`, completed 11:41:51), single-sided,
  scan `ramp-g14.png`:

| target | measured | target | measured | target | measured |
|---|---|---|---|---|---|
| 0% | 0.0% | 35% | 31.7% | 70% | 82.0% |
| 5% | 0.2% | 40% | 39.9% | 75% | 81.4% |
| 10% | 1.9% | 45% | 37.4% | 80% | 95.6% |
| 15% | 3.5% | 50% | 54.3% | 85% | 97.3% |
| 20% | 14.0% | 55% | 61.9% | 90% | 95.0% |
| 25% | 19.5% | 60% | 61.0% | 95% | 100.0% |
| 30% | 17.4% | 65% | 74.8% | 100% | 100.0% |

- `mean_abs_error_10_90 = 7.53` points (improved from 7.89); fit suggested
  1.34 (the model/noise is flat around 1.3-1.5 because the spatial bias and
  shadow compression dominate the residual).
- Midtones improved: middle column 50% -> 54.3% (was 56.9%), 65% -> 74.8%
  (was 78.8%), 70% -> 82.0% (was 84.0%).
- Decision: keep `kSmoothGamma = 1.40` as final. Ruling: accept despite the
  ±5-point acceptance target not being met on this printer — residual is
  dominated by horizontal density non-uniformity (same nominal patch varies
  ~8-10 points between left and right columns) and nonlinear shadow dot gain
  that a single gamma cannot invert. A calibrated piecewise/LUT compensation
  is left as a follow-up. Cost if wrong: shadows remain darker than nominal
  (e.g. 80% target prints ~95%) and gradients show highlight/shadow
  compression; no effect on TextSharp/Image/Diagram/HighContrast.

## Mode validation sheets

Sheet: `build/mode-sheet.pdf` (`tools/make-mode-sheet.swift`): continuous
gray gradient strip, three soft radial-gradient blobs (dark/mid/light), 0.3 pt
hatch, 6/8/10 pt text, 100 mm ruler.

| Job | Mode / options | Scan | Completed |
|---|---|---|---|
| 931 | Image (BlueNoise default) `-t mode-image-bn` | `mode-image-bn.png` | 11:44:54 |
| 932 | Image + Atkinson `-o brlaserImageDither=Atkinson -t mode-image-at` | `mode-image-at.png` | 11:45:00 |
| 933 | Diagram (BlueNoise default) `-t mode-diagram-bn` | `mode-diagram-bn.png` | 11:45:10 |
| 934 | Diagram + ClusteredDot `-o brlaserDiagramScreen=ClusteredDot -t mode-diagram-cl` | `mode-diagram-cl.png` | 11:45:18 |
| 935 | SmoothGradients `-t mode-smooth` | `mode-smooth.png` | 11:45:25 |
| 936 | HighContrast `-t mode-hc` | `mode-hc.png` | 11:45:31 |

### Geometry (Diagram HQ1200 gate re-check on the mode sheet)

Ruler line span measured along the scanned line (per-x minimum in y 3420..3700,
dark <130): Image BN/Atkinson 2459 px, Diagram BN 2457 px, Diagram Clustered
2457 px, Smooth 2457 px, HighContrast 2457 px. Diagram (HQ1200, PPD sets
1200x1200) prints the same physical size as the 600 dpi modes (ratio 0.999),
matching the Task 4 gate result.

### Gradient strip (measured ink coverage across the strip, relative profile)

- Image BlueNoise: smooth stochastic grain, no visible pattern; highlights
  print clean, midtones rise steadily, shadow half saturates to near-solid
  black (50%+ input coverage compresses heavily because single-pixel dots
  merge on the laser engine); blobs show fine grain, no banding.
- Image Atkinson: crisp, high-contrast look; highlights clip to pure white
  longer (first ~15% of the ramp prints white), midtones rise quickly, shadows
  reach solid black early; blobs look clean with punchier contrast; hatch and
  6/8/10 pt text crisp.
- Diagram BlueNoise (HQ1200): fine-dot texture; gradient darkens earlier than
  the 600 dpi Image sheet (finer 1200 dpi dots suffer more dot gain in
  midtones/shadows: 28% ink at x~900 px vs 5% for 600 dpi Image); blobs big
  and smooth; hatch/text/ruler print cleanly at HQ.
- Diagram ClusteredDot (HQ1200): classic clustered-dot texture visible in the
  blobs; gradient ramps more gradually than Diagram BlueNoise and keeps
  shadow separation longer (plateau reached near the right end); text/hatch
  fine and clean.
- SmoothGradients (clustered dot 45°, dot-gain gamma 1.40): most gradual
  gradient response (coverage reaches maximum only near the right end);
  blobs show the clustered-dot screen texture and soft gradient banding
  (expected for a 70 lpi AM screen); text/hatch ok.
- HighContrast: pure hard threshold, zero dither: gradient strip is pure white
  until the input crosses 50% coverage then pure black (step at mid-strip);
  only the darkest blob prints (solid black disk), the mid/light blobs are
  absent; hatch and text print crisp pure black/white.

### Notes / artifacts

- A few toner specks and faint scan/paper marks appear on some sheets (not
  driver artifacts); no driver/filter errors in any job (`lpstat` all
  completed, error_log clean).
- No tuning change was needed from the mode sheets beyond the dot-gain gamma
  already applied.
