#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The host tests this firmware must pass: Carnac OS's own (src/host/run_tests.sh) but for the two that need its author's
# machine (drive_tables compares libm's last digit, web_emu needs Emscripten), and the panel test. Run
# src/host/x0x_unity_check.sh first: it makes the font header.
cd "$(dirname "$0")/.."
OUT=/tmp/undertow_tests; mkdir -p $OUT
OUT=$OUT CLANG=${CLANG:-$(command -v clang)} sh src/host/run_tests.sh | tee $OUT/log
FAILED=$(grep '^  FAIL' $OUT/log | grep -vE 'drive_tables|web_emu')
[ -z "$FAILED" ] || { echo "host: FAILED"; exit 1; }
DSP=$(ls src/dsp/?*.c | grep -v engine.c | grep -v test_wavetables.c)
gcc -O2 -w -Isrc -Isrc/dsp -Isrc/hardware -Ix0x-firmware/firmware/src -I/tmp/x0x_unity_check/gen $DSP \
    src/host/pcm_images_host.c src/host/foundations_image_host.c src/host/test_panel_drift.c -lm -o $OUT/panel || exit 1
$OUT/panel $OUT
