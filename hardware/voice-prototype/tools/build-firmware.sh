#!/bin/zsh
set -euo pipefail
cd "${0:A:h}/.."
: "${ARDUINO_CLI:=/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli}"
"$ARDUINO_CLI" compile --fqbn 'esp32:esp32:esp32cam:UploadSpeed=115200,FlashFreq=40,FlashMode=dio' --build-property 'compiler.cpp.extra_flags=-DREMI_BOARD=2 -DREMI_VOICE_PROTOTYPE=1' --output-dir build/esp32-cam ../firmware/Remi_Device
