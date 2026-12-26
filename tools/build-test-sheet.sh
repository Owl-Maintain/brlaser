#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p build
swift tools/make-test-sheet.swift build/test-sheet.pdf
head -c 5 build/test-sheet.pdf | grep -q '%PDF-' || { echo "not a PDF: build/test-sheet.pdf" >&2; exit 1; }
size=$(stat -f%z build/test-sheet.pdf)
[ "$size" -gt 10240 ] || { echo "PDF too small: $size bytes" >&2; exit 1; }
echo "built build/test-sheet.pdf ($size bytes)"
