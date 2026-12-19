#!/usr/bin/env bash
# Reproducible build of the EXPERIMENTAL, UNTESTED KF8XX firmware for STM32F103CB 4-in-1 modules (iRangeX IRX4 Plus).
# Same recipe as the upstream release script for mm-stm-serial-<order>-air: MULTI_AIR on, PPM off.
#
# Pinned tools (see BUILD_VALIDATION.md): arduino-cli 0.32.2, multi4in1:STM32F1 1.3.1, xpack-arm-none-eabi-gcc 8.3.1-1.4
#
#   build_irx4plus.sh <source tree> <output dir> <label> [variant]
#     variant: enabled (default) | disabled (KF8XX_NRF24L01_INO commented out) | asis (no KF8XX edit, for upstream trees)
# Builds AETR, TAER and RETA unless ORDERS is set. DISABLE_PROTOCOLS="A_INO B_INO" leaves protocols out (reduced build). RF_FIX=1|2|3 selects an RF transport variant. The source tree is not modified: each build works on a copy.
set -euo pipefail
SRC=$(cd "$1" && pwd); OUT=$(mkdir -p "$2" && cd "$2" && pwd); LABEL=$3; VARIANT=${4:-enabled}
CLI=${ARDUINO_CLI:-arduino-cli}
FQBN=multi4in1:STM32F1:multistm32f103cb:debug_option=none
WORK=${WORK:-$(mktemp -d)}
for ORDER in ${ORDERS:-AETR TAER RETA}; do
	T="$WORK/$LABEL-$ORDER"
	rm -rf "$T"; mkdir -p "$T"
	cp -r "$SRC/Multiprotocol" "$T/Multiprotocol"
	C="$T/Multiprotocol/_Config.h"
	[ "$(grep -c '^#define AETR$' "$C")" = 1 ] || { echo "unexpected channel order in _Config.h" >&2; exit 1; }
	sed -i "s/^#define AETR\$/#define $ORDER/" "$C"
	sed -i 's/^\([[:blank:]]*\)\(#define[[:blank:]]*ENABLE_PPM\b\)/\1\/\/\2/' "$C"
	echo "#define MULTI_AIR " >> "$C"
	case "$VARIANT" in
		enabled)  grep -q '^#define[[:blank:]]*KF8XX_NRF24L01_INO' "$C" || { echo "KF8XX not enabled in _Config.h" >&2; exit 1; } ;;
		disabled) sed -i 's/^\(#define[[:blank:]]*KF8XX_NRF24L01_INO\)/\/\/\1/' "$C" ;;
		asis)     ;;
		*) echo "unknown variant" >&2; exit 1 ;;
	esac
	for P in ${DISABLE_PROTOCOLS:-}; do	# optional: protocols left out of this build, e.g. "CFLIE_NRF24L01_INO MJXQ_CCNRF_INO"
		[ "$(grep -c "^#define[[:blank:]]*$P\b" "$C")" = 1 ] || { echo "$P is not enabled in _Config.h" >&2; exit 1; }
		sed -i "s/^\(#define[[:blank:]]*$P\b\)/\/\/\1/" "$C"
	done
	[ -z "${RF_FIX:-}" ] || echo "#define KF8XX_RF_FIX $RF_FIX" >> "$C"	# optional: RF transport variant 1, 2 or 3 (diagnostic builds)
	"$CLI" compile -b "$FQBN" --build-path "$T/build" "$T/Multiprotocol/Multiprotocol.ino" > "$T/compile.log" 2>&1 || { tail -30 "$T/compile.log" >&2; exit 1; }
	cp "$T/build/Multiprotocol.ino.bin" "$OUT/$LABEL-$ORDER.bin"
	cp "$T/build/Multiprotocol.ino.elf" "$OUT/$LABEL-$ORDER.elf"
	cp "$T/build/Multiprotocol.ino.map" "$OUT/$LABEL-$ORDER.map" 2>/dev/null || true
	grep -E "Sketch uses|Global variables" "$T/compile.log" | sed "s/^/$LABEL-$ORDER: /"
done
(cd "$OUT" && sha256sum "$LABEL"-*.bin)
