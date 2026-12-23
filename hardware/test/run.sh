#!/bin/zsh
# Computer-side checks for the device firmware. Needs a C++17 compiler.
set -euo pipefail
cd "${0:A:h}/.."
OUT=$(mktemp -d)
FW=firmware/Remi_Device
c++ -std=c++17 -g -fsanitize=address,undefined -Wall -I"$FW" test/test.cpp "$FW"/{arabic,voice_text,gfx}.cpp -o "$OUT/test"
"$OUT/test"
c++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -I"$FW" test/potlid_test.cpp -o "$OUT/potlid"
"$OUT/potlid"
cmp "$FW/cam_link.h" firmware/Remi_Cam_Wired/cam_link.h
c++ -std=c++17 -g -fsanitize=address,undefined -Wall -I"$FW" test/cam_link_test.cpp -o "$OUT/cam_link"
"$OUT/cam_link"
cc -g -c "$FW/qrcode.c" -o "$OUT/qrcode.o"
c++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -I"$FW" -Ipreview test/ui_test.cpp "$FW"/{ui,remi,gfx,synth,arabic,voice_text}.cpp "$OUT/qrcode.o" -o "$OUT/ui_test"
"$OUT/ui_test"
rm -rf "$OUT"
