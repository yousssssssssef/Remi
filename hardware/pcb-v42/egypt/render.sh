#!/bin/sh
set -eu
cd "$(dirname "$0")"
python3 make.py
profile=$(mktemp -d)
trap 'rm -rf "$profile"' EXIT
"${CHROME:-/Applications/Google Chrome.app/Contents/MacOS/Google Chrome}" --user-data-dir="$profile" --headless --disable-gpu --no-pdf-header-footer --print-to-pdf="$PWD/Remi-EG.pdf" "file://$PWD/Remi-EG.html"
