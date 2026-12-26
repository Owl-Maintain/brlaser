#!/usr/bin/env python3
"""Measure the SmoothGradients ramp print and suggest kSmoothGamma.

Usage: fit_dotgain.py <ramp-scan.png> [gamma_used]

If gamma_used is omitted it is read from kSmoothGamma in src/tuning.h
(the current tree's value at scan time is what produced the print).

Reads the 600 dpi scan of build/ramp-sheet.pdf (same layout as
tools/make-ramp-sheet.swift), measures the printed darkness of each 5% patch
relative to the 0%/100% patches, prints the target/measured coverage table,
and fits a new pre-screen gamma g (grid 0.80..2.00 step 0.01).

Model: for a requested coverage p, the screen receives s = p^g (tone LUT).
With the scanned print made at gamma_used = g0, measured darkness m_i was
produced by screen coverage s_i = p_i^g0. For a candidate g, predicted
darkness is m interpolated at s' = p_i^g over the sorted (s_i, m_i) points;
choose g minimising sum (predicted - p_i)^2.
"""
import os
import re
import sys
from PIL import Image

PAGE_W_PT = 595.0
PAGE_H_PT = 842.0
COLS = 3
ROWS = 7
MARGIN_X_PT = 28.0
MARGIN_TOP_PT = 34.0
CELL_W_PT = (PAGE_W_PT - 2 * MARGIN_X_PT) / COLS
CELL_H_PT = 108.0
LABEL_H_PT = 14.0
PATCH_INSET_X_PT = 10.0
PATCH_W_PT = CELL_W_PT - 2 * PATCH_INSET_X_PT
PATCH_H_PT = 82.0
SAMPLE_INSET_X_PT = 30.0
SAMPLE_INSET_Y_PT = 22.0


def patch_rect_pt(i):
    col = i % COLS
    row = i // COLS
    cell_x = MARGIN_X_PT + col * CELL_W_PT
    cell_top = MARGIN_TOP_PT + row * CELL_H_PT
    # Sample only the central area: printed/scanned content can be shifted by
    # ~8 pt relative to the PDF grid, which would contaminate patch edges.
    x0 = cell_x + PATCH_INSET_X_PT + SAMPLE_INSET_X_PT
    top = cell_top + LABEL_H_PT + SAMPLE_INSET_Y_PT
    x1 = cell_x + PATCH_INSET_X_PT + PATCH_W_PT - SAMPLE_INSET_X_PT
    bottom = cell_top + LABEL_H_PT + PATCH_H_PT - SAMPLE_INSET_Y_PT
    return x0, top, x1, bottom


def mean_patch(img, i, sx, sy):
    x0, top, x1, bottom = patch_rect_pt(i)
    px0 = int(round(x0 * sx))
    px1 = int(round(x1 * sx))
    py0 = int(round(top * sy))
    py1 = int(round(bottom * sy))
    crop = img.crop((px0, py0, px1, py1))
    data = crop.tobytes()
    return sum(data) / len(data)


def interpolate(points, x):
    if x <= points[0][0]:
        return points[0][1]
    if x >= points[-1][0]:
        return points[-1][1]
    for (xa, ya), (xb, yb) in zip(points, points[1:]):
        if xa <= x <= xb:
            if xb == xa:
                return (ya + yb) / 2
            t = (x - xa) / (xb - xa)
            return ya + t * (yb - ya)
    return points[-1][1]


def tuning_gamma():
    """Read kSmoothGamma from src/tuning.h next to this script."""
    here = os.path.dirname(os.path.abspath(__file__))
    tuning = os.path.join(here, "..", "src", "tuning.h")
    try:
        with open(tuning, encoding="utf-8") as f:
            text = f.read()
    except OSError:
        return None
    m = re.search(r"kSmoothGamma\s*=\s*([0-9]*\.?[0-9]+)", text)
    return float(m.group(1)) if m else None


def main():
    if len(sys.argv) < 2:
        print("usage: fit_dotgain.py <ramp-scan.png> [gamma_used]", file=sys.stderr)
        sys.exit(2)
    path = sys.argv[1]
    if len(sys.argv) > 2:
        gamma_used = float(sys.argv[2])
    else:
        gamma_used = tuning_gamma()
        if gamma_used is None:
            print("cannot read kSmoothGamma from src/tuning.h; pass gamma_used explicitly", file=sys.stderr)
            sys.exit(2)
    print(f"gamma_used={gamma_used:.2f}")
    img = Image.open(path).convert("L")
    w, h = img.size
    sx = w / PAGE_W_PT
    sy = h / PAGE_H_PT
    means = [mean_patch(img, i, sx, sy) for i in range(COLS * ROWS)]
    white = means[0]
    black = means[-1]
    span = white - black
    if span <= 0:
        print("invalid scan: white <= black", file=sys.stderr)
        sys.exit(1)
    targets = [i * 5 / 100.0 for i in range(COLS * ROWS)]
    measured = [max(0.0, min(1.0, (white - m) / span)) for m in means]

    print("target  measured  (coverage, %)")
    for p, m in zip(targets, measured):
        print(f"{p*100:5.0f}%  {m*100:6.1f}%")

    pairs = sorted((p ** gamma_used, m) for p, m in zip(targets, measured))
    best_g = gamma_used
    best_err = None
    g = 0.80
    while g <= 2.0001:
        err = 0.0
        for p in targets:
            s = p ** g
            pred = interpolate(pairs, s)
            err += (pred - p) ** 2
        if best_err is None or err < best_err:
            best_err = err
            best_g = g
        g += 0.01
    mid_err = 0.0
    mid_n = 0
    for p, m in zip(targets, measured):
        if 0.1 <= p <= 0.9:
            mid_err += abs(m - p)
            mid_n += 1
    print(f"mean_abs_error_10_90={mid_err / mid_n * 100:.2f} points (at gamma {gamma_used})")
    print(f"suggested_gamma={best_g:.2f}")


if __name__ == "__main__":
    main()
