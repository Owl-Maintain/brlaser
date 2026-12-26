#!/bin/bash
# End-to-end checks for rastertobrlaser on generated CUPS rasters.
# Usage: test_8bit_e2e.sh <rastertobrlaser> <mkrast8> <workdir>
set -euo pipefail
FILTER="$1"
MKRAST="$2"
WORK="$3"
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

echo "test_8bit_e2e: OK"
