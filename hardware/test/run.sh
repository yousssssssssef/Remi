#!/bin/zsh
# Computer-side checks for the device firmware. Needs a C++17 compiler.
set -euo pipefail
cd "${0:A:h}/.."
OUT=$(mktemp -d)
FW=firmware/Remi_Device
c++ -std=c++17 -g -fsanitize=address,undefined -Wall -I"$FW" test/test.cpp "$FW"/{arabic,voice_text,gfx}.cpp -o "$OUT/test"
"$OUT/test"
rm -rf "$OUT"
