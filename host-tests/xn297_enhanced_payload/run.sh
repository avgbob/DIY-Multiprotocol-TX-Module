#!/bin/sh
# Host regression for XN297_ReadEnhancedPayload. Not part of the firmware image.
set -eu
cd "$(dirname "$0")"
ROOT="$(cd ../.. && pwd)"
OUT="${TMPDIR:-/tmp}/xn297_read_enhanced_test"
gcc -std=c11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined \
	-fno-sanitize-recover=address,undefined \
	-o "$OUT" test_read_enhanced.c
export ASAN_OPTIONS="${ASAN_OPTIONS:-abort_on_error=1:detect_leaks=0:halt_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:print_stacktrace=1}"
"$OUT" "$ROOT/Multiprotocol/XN297_EMU.ino"
