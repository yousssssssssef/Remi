#!/bin/zsh
set -euo pipefail
cd "${0:A:h}/.."
: "${WASI_SDK:=$HOME/.local/share/wasi-sdk-34}"
FW=../firmware/Remi_Device
"$WASI_SDK/bin/clang++" --target=wasm32-wasip1 --sysroot="$WASI_SDK/share/wasi-sysroot" -std=c++17 -O2 -flto -fno-exceptions -fno-rtti -mexec-model=reactor -I"$FW" tools/wasm.cpp "$FW/voice_ui.cpp" "$FW/voice_text.cpp" "$FW/gfx.cpp" -Wl,--strip-all -Wl,--initial-memory=8388608 -o web/voice.wasm
clang++ -std=c++17 -fsanitize=address,undefined -I"$FW" tests/display.cpp "$FW/voice_ui.cpp" "$FW/voice_text.cpp" "$FW/gfx.cpp" -o build/display-test
build/display-test
