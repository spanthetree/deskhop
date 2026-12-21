#!/bin/sh
# Host tests: mouse routing (src/mouse.c stock, stacked and calibrated) and keyboard report parsing.
set -e
cd "$(dirname "$0")"
out=${TMPDIR:-/tmp}/deskhop-host-tests
# Headers that include "main.h" look in their own folder first, so link them next to the stub
rm -rf "$out" && mkdir -p "$out/inc"
for h in ../../src/include/*.h; do [ "${h##*/}" = main.h ] || ln -s "$PWD/$h" "$out/inc/"; done
cp -r stub/* "$out/inc/"
# TinyUSB's hid.h warns that the host is no known MCU: -Wno-cpp
flags="-std=gnu11 -Wall -Wno-cpp -Wno-unused-function -Wno-address-of-packed-member -I$out/inc -I../../pico-sdk/lib/tinyusb/src -lm"
cc mouse_test.c ../../src/mouse.c $flags -o "$out/stock"
cc mouse_test.c ../../src/mouse.c $flags -DDH_LAYOUT_STACKED -o "$out/stacked"
# Upper estimate calibrated for the model's 2560x1440 displays at 1 px per count
cc mouse_test.c ../../src/mouse.c $flags -DDH_LAYOUT_STACKED -DDH_STACKED_UPPER_X_PCT=80 -DDH_STACKED_UPPER_Y_PCT=81 -o "$out/calibrated"
cc kbd_test.c ../../src/hid_parser.c ../../src/hid_report.c ../../src/keyboard.c $flags -o "$out/kbd"
"$out/stock"
"$out/stacked"
"$out/calibrated"
"$out/kbd"
