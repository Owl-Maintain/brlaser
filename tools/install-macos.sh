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
