#!/usr/bin/env python3
"""Measure horizontal scale features in a 600 dpi scan of the test sheet.

Outputs:
  bar_run=<px> y=<row>      longest dark horizontal run in the reversed-text
                            band (y 1900..2350): the solid black reversed 10 pt
                            bar, ~2190 px at 1:1. This is the scale metric; it
                            is unaffected by thin-line thickness or slight page
                            rotation in the scan.
  longest_run=<px> y=<row>  longest dark horizontal run anywhere on the page
                            (400 pt hairline ~3320 px, ruler 100 mm line
                            ~2360 px when continuous at 600 dpi).

Usage: measure-sheet.py <scan.png>
"""
import sys
from PIL import Image


def measure(path, threshold=100, max_gap=2):
    img = Image.open(path).convert("L")
    w, h = img.size
    data = img.point(lambda p: 255 if p < threshold else 0).tobytes()
    longest = (0, -1)
    bar = (0, -1)
    for y in range(h):
        row = data[y * w:(y + 1) * w]
        pos = 0
        run_start = None
        last_dark = -10
        best_row = 0
        while True:
            x = row.find(b"\xff", pos)
            if x < 0:
                break
            if run_start is not None and x - last_dark - 1 <= max_gap:
                length = x - run_start + 1
            else:
                run_start = x
                length = 1
            last_dark = x
            if length > best_row:
                best_row = length
            pos = x + 1
        if best_row > longest[0]:
            longest = (best_row, y)
        if 1900 <= y <= 2350 and best_row > bar[0]:
            bar = (best_row, y)
    return bar, longest


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("usage: measure-sheet.py <scan.png>", file=sys.stderr)
        sys.exit(2)
    bar, longest = measure(sys.argv[1])
    print(f"bar_run={bar[0]} y={bar[1]}")
    print(f"longest_run={longest[0]} y={longest[1]}")
