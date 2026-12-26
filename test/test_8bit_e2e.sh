#!/bin/bash
# End-to-end checks for rastertobrlaser on generated CUPS rasters.
# Usage: test_8bit_e2e.sh <rastertobrlaser> <mkrast8> <workdir> <brdecode>
set -euo pipefail
FILTER="$1"
MKRAST="$2"
WORK="$3"
BRDECODE="$4"
TMP="$WORK/e2e"
rm -rf "$TMP"
mkdir -p "$TMP"

file_size() {
  stat -f%z "$1" 2>/dev/null || stat -c%s "$1"
}

# Case 1: 8-bit grayscale input must be accepted and encoded.
"$MKRAST" "$TMP/gray8.raster" 64 16 128 8
set +e
"$FILTER" 1 tester job 1 "brlaserQuality=TextSharp" "$TMP/gray8.raster" > "$TMP/out8.prn" 2> "$TMP/err8"
rc=$?
set -e
[ "$rc" -eq 0 ] || { echo "case1: filter exited $rc"; cat "$TMP/err8"; exit 1; }
grep -q 'PAGE: 1 1' "$TMP/err8" || { echo "case1: missing PAGE line"; cat "$TMP/err8"; exit 1; }
grep -aq '@PJL SET RESOLUTION = 600' "$TMP/out8.prn" || { echo "case1: missing PJL header"; exit 1; }
[ "$(file_size "$TMP/out8.prn")" -gt 300 ] || { echo "case1: output too small"; exit 1; }
if ! head -c 128 "$TMP/out8.prn" | cmp -s - <(head -c 128 /dev/zero); then
  echo "case1: first 128 bytes are not zero"; exit 1
fi

# Case 2: 1-bit raster passes through the existing path unchanged.
"$MKRAST" "$TMP/bw.raster" 64 16 128 1
set +e
"$FILTER" 1 tester job 1 "" "$TMP/bw.raster" > "$TMP/out1.prn" 2> "$TMP/err1"
rc=$?
set -e
[ "$rc" -eq 0 ] || { echo "case2: filter exited $rc"; cat "$TMP/err1"; exit 1; }
grep -q 'PAGE: 1 1' "$TMP/err1" || { echo "case2: missing PAGE line"; cat "$TMP/err1"; exit 1; }
[ "$(file_size "$TMP/out1.prn")" -gt 300 ] || { echo "case2: output too small"; exit 1; }

# Case 3: an all-white 8-bit page encodes cleanly.
"$MKRAST" "$TMP/white.raster" 64 16 0 8
set +e
"$FILTER" 1 tester job 1 "" "$TMP/white.raster" > "$TMP/outw.prn" 2> "$TMP/errw"
rc=$?
set -e
[ "$rc" -eq 0 ] || { echo "case3: filter exited $rc"; cat "$TMP/errw"; exit 1; }
grep -q 'PAGE: 1 1' "$TMP/errw" || { echo "case3: missing PAGE line"; cat "$TMP/errw"; exit 1; }

# Case 4: truncated raster input must not crash the filter.
set +e
head -c 1850 "$TMP/gray8.raster" | "$FILTER" 1 tester job 1 "" > /dev/null 2> "$TMP/err_trunc"
rc=$?
set -e
[ "$rc" -lt 128 ] || { echo "case4: filter crashed with signal (exit $rc)"; exit 1; }

# Case 5: oversized 8-bit header (width > 32768) is rejected without allocating.
"$MKRAST" "$TMP/huge.raster" 40000 16 128 8
set +e
"$FILTER" 1 tester job 1 "" "$TMP/huge.raster" > "$TMP/outh.prn" 2> "$TMP/errh"
rc=$?
set -e
{ [ "$rc" -ne 0 ] && [ "$rc" -lt 128 ]; } || { echo "case5: oversized width not rejected (exit $rc)"; exit 1; }
grep -q 'Bogus raster data' "$TMP/errh" || { echo "case5: missing Bogus raster data"; cat "$TMP/errh"; exit 1; }

# Case 6: cupsInteger[13] selects Graphics (error diffusion) vs TextSharp.
"$MKRAST" "$TMP/text.raster" 64 32 128 8 0 0 0 1
"$MKRAST" "$TMP/gfx.raster" 64 32 128 8 1 0 0 1
set +e
"$FILTER" 1 tester job 1 "" "$TMP/text.raster" > "$TMP/out_text.prn" 2> "$TMP/err_text"
rc_text=$?
"$FILTER" 1 tester job 1 "" "$TMP/gfx.raster" > "$TMP/out_gfx.prn" 2> "$TMP/err_gfx"
rc_gfx=$?
set -e
[ "$rc_text" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_text" || { echo "case6: TextSharp failed"; cat "$TMP/err_text"; exit 1; }
[ "$rc_gfx" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_gfx" || { echo "case6: Graphics failed"; cat "$TMP/err_gfx"; exit 1; }
if cmp -s "$TMP/out_text.prn" "$TMP/out_gfx.prn"; then
  echo "case6: Graphics output identical to TextSharp"; exit 1
fi

# Case 7: cupsInteger[14]/[15] select the PJL improvement settings.
"$MKRAST" "$TMP/flags.raster" 64 16 128 8 0 1 1 1
set +e
"$FILTER" 1 tester job 1 "" "$TMP/flags.raster" > "$TMP/out_flags.prn" 2> "$TMP/err_flags"
rc=$?
set -e
[ "$rc" -eq 0 ] || { echo "case7: filter failed (exit $rc)"; cat "$TMP/err_flags"; exit 1; }
grep -aq '@PJL SET LESSPAPERCURL=ON' "$TMP/out_flags.prn" || { echo "case7: missing LESSPAPERCURL=ON"; exit 1; }
grep -aq '@PJL SET FIXINTENSITYUP=ON' "$TMP/out_flags.prn" || { echo "case7: missing FIXINTENSITYUP=ON"; exit 1; }

# Case 8: two-page raster encodes both pages (converter per page).
"$MKRAST" "$TMP/two.raster" 64 16 128 8 0 0 0 2
set +e
"$FILTER" 1 tester job 1 "" "$TMP/two.raster" > "$TMP/out_two.prn" 2> "$TMP/err_two"
rc=$?
set -e
[ "$rc" -eq 0 ] || { echo "case8: filter failed (exit $rc)"; cat "$TMP/err_two"; exit 1; }
grep -q 'PAGE: 1 1' "$TMP/err_two" || { echo "case8: missing page 1"; cat "$TMP/err_two"; exit 1; }
grep -q 'PAGE: 2 1' "$TMP/err_two" || { echo "case8: missing page 2"; cat "$TMP/err_two"; exit 1; }

# Case 9: Image blue noise vs Atkinson produce different output.
"$MKRAST" "$TMP/img_bn.raster" 128 32 128 8 2 0 0 1 0 0
"$MKRAST" "$TMP/img_at.raster" 128 32 128 8 2 0 0 1 1 0
set +e
"$FILTER" 1 tester job 1 "" "$TMP/img_bn.raster" > "$TMP/out_img_bn.prn" 2> "$TMP/err_img_bn"
rc_bn=$?
"$FILTER" 1 tester job 1 "" "$TMP/img_at.raster" > "$TMP/out_img_at.prn" 2> "$TMP/err_img_at"
rc_at=$?
set -e
[ "$rc_bn" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_img_bn" || { echo "case9: Image BlueNoise failed"; cat "$TMP/err_img_bn"; exit 1; }
[ "$rc_at" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_img_at" || { echo "case9: Image Atkinson failed"; cat "$TMP/err_img_at"; exit 1; }
if cmp -s "$TMP/out_img_bn.prn" "$TMP/out_img_at.prn"; then
  echo "case9: Image dithers identical"; exit 1
fi

# Case 10: HighContrast (hard threshold) differs from TextSharp on gray 125.
"$MKRAST" "$TMP/hc.raster" 64 16 125 8 5 0 0 1
"$MKRAST" "$TMP/tc.raster" 64 16 125 8 0 0 0 1
set +e
"$FILTER" 1 tester job 1 "" "$TMP/hc.raster" > "$TMP/out_hc.prn" 2> "$TMP/err_hc"
rc_hc=$?
"$FILTER" 1 tester job 1 "" "$TMP/tc.raster" > "$TMP/out_tc.prn" 2> "$TMP/err_tc"
rc_tc=$?
set -e
[ "$rc_hc" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_hc" || { echo "case10: HighContrast failed"; cat "$TMP/err_hc"; exit 1; }
[ "$rc_tc" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_tc" || { echo "case10: TextSharp failed"; cat "$TMP/err_tc"; exit 1; }
if cmp -s "$TMP/out_hc.prn" "$TMP/out_tc.prn"; then
  echo "case10: HighContrast identical to TextSharp"; exit 1
fi

# Case 11: SmoothGradients (gamma 1.3) differs from Diagram clustered (gamma 1.0).
"$MKRAST" "$TMP/smooth.raster" 64 32 128 8 4 0 0 1
"$MKRAST" "$TMP/diag_cl.raster" 64 32 128 8 3 0 0 1 0 1
set +e
"$FILTER" 1 tester job 1 "" "$TMP/smooth.raster" > "$TMP/out_smooth.prn" 2> "$TMP/err_smooth"
rc_sm=$?
"$FILTER" 1 tester job 1 "" "$TMP/diag_cl.raster" > "$TMP/out_diag_cl.prn" 2> "$TMP/err_diag_cl"
rc_dc=$?
set -e
[ "$rc_sm" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_smooth" || { echo "case11: SmoothGradients failed"; cat "$TMP/err_smooth"; exit 1; }
[ "$rc_dc" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_diag_cl" || { echo "case11: Diagram clustered failed"; cat "$TMP/err_diag_cl"; exit 1; }
if cmp -s "$TMP/out_smooth.prn" "$TMP/out_diag_cl.prn"; then
  echo "case11: SmoothGradients identical to Diagram clustered"; exit 1
fi

# Case 12: Diagram blue noise vs clustered dot differ.
"$MKRAST" "$TMP/diag_bn.raster" 128 32 128 8 3 0 0 1 0 0
"$MKRAST" "$TMP/diag_cl2.raster" 128 32 128 8 3 0 0 1 0 1
set +e
"$FILTER" 1 tester job 1 "" "$TMP/diag_bn.raster" > "$TMP/out_diag_bn.prn" 2> "$TMP/err_diag_bn"
rc_bn2=$?
"$FILTER" 1 tester job 1 "" "$TMP/diag_cl2.raster" > "$TMP/out_diag_cl2.prn" 2> "$TMP/err_diag_cl2"
rc_dc2=$?
set -e
[ "$rc_bn2" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_diag_bn" || { echo "case12: Diagram BlueNoise failed"; cat "$TMP/err_diag_bn"; exit 1; }
[ "$rc_dc2" -eq 0 ] && grep -q 'PAGE: 1 1' "$TMP/err_diag_cl2" || { echo "case12: Diagram ClusteredDot failed"; cat "$TMP/err_diag_cl2"; exit 1; }
if cmp -s "$TMP/out_diag_bn.prn" "$TMP/out_diag_cl2.prn"; then
  echo "case12: Diagram screens identical"; exit 1
fi

# Case 13: a two-page mask-mode job restarts the screen phase on page 2
# (page 1 and page 2 decoded bitmaps must be identical).
"$MKRAST" "$TMP/two_bn.raster" 64 32 128 8 2 0 0 2 0 0
set +e
"$FILTER" 1 tester job 1 "" "$TMP/two_bn.raster" > "$TMP/two_bn.prn" 2> "$TMP/err_two_bn"
rc=$?
set -e
[ "$rc" -eq 0 ] || { echo "case13: filter failed (exit $rc)"; cat "$TMP/err_two_bn"; exit 1; }
grep -q 'PAGE: 1 1' "$TMP/err_two_bn" || { echo "case13: missing page 1"; cat "$TMP/err_two_bn"; exit 1; }
grep -q 'PAGE: 2 1' "$TMP/err_two_bn" || { echo "case13: missing page 2"; cat "$TMP/err_two_bn"; exit 1; }
"$BRDECODE" "$TMP/two_bn.prn" > /dev/null 2> "$TMP/br_two.err"
[ -f "$TMP/two_bn.prn-1.pbm" ] && [ -f "$TMP/two_bn.prn-2.pbm" ] || { echo "case13: brdecode produced no page bitmaps"; cat "$TMP/br_two.err"; exit 1; }
if ! cmp -s "$TMP/two_bn.prn-1.pbm" "$TMP/two_bn.prn-2.pbm"; then
  echo "case13: page 2 screen phase differs from page 1"; exit 1
fi

echo "test_8bit_e2e: OK"
