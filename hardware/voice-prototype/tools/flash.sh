#!/bin/zsh
set -euo pipefail
cd "${0:A:h}/.."
if [[ $# -ne 1 || "$1" != /dev/cu.* ]]; then
 echo 'Usage: zsh tools/flash.sh /dev/cu.YOUR-ESP-PORT'; exit 1
fi
: "${ARDUINO_CLI:=/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli}"
if [[ ! -f build/esp32-cam/Remi_Device.ino.bin ]]; then echo 'Run zsh tools/build-firmware.sh first.'; exit 1; fi
# Standard Arduino upload writes bootloader, table and app, preserving NVS settings.
"$ARDUINO_CLI" upload --port "$1" --fqbn 'esp32:esp32:esp32cam:UploadSpeed=115200,FlashFreq=40,FlashMode=dio' --input-dir build/esp32-cam ../firmware/Remi_Device
