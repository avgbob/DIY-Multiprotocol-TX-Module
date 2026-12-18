#!/usr/bin/env bash
# Controlled diagnostic builds for the "near full flash" question. AETR only. Nothing here is a release build.
#   A  full KF8XX build (the existing experimental binary, rebuilt and compared by hash)
#   B  KF8XX build with four unrelated protocols left out (more than 4 KB free)
#   C  B plus inert padding up to the flash footprint of A (same protocol list as B)
#   D  unmodified upstream source plus inert padding up to the flash footprint of A (upstream protocol list)
#
#   build_diagnostics.sh <kf8xx tree> <upstream tree> <output dir>
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
KF=$(cd "$1" && pwd); UP=$(cd "$2" && pwd); OUT=$(mkdir -p "$3" && cd "$3" && pwd)
export WORK=${WORK:-$(mktemp -d)} ORDERS=AETR
REDUCED="CFLIE_NRF24L01_INO MJXQ_CCNRF_INO WK2x01_CYRF6936_INO BUGS_A7105_INO"
size_of() { stat -c %s "$1"; }

"$HERE/build_irx4plus.sh" "$KF" "$OUT" diagA-full enabled
TARGET=$(size_of "$OUT/diagA-full-AETR.bin")
DISABLE_PROTOCOLS="$REDUCED" "$HERE/build_irx4plus.sh" "$KF" "$OUT" diagB-reduced enabled

padded() {	# <tree> <label> <variant> <disable list>
	local tree=$1 label=$2 variant=$3 disable=$4 tmp="$WORK/src-$2" n=0 base=0
	rm -rf "$tmp"; mkdir -p "$tmp"; cp -r "$tree/Multiprotocol" "$tmp/Multiprotocol"
	local r try
	# Section alignment makes the image grow in 16-byte steps with the .text padding. A few .rodata bytes select
	# the remainder. For each remainder: build, correct the .text padding by the difference, build again.
	for r in 0 4 8 12; do
		n=64
		for try in 1 2 3 4; do
			python3 -I "$HERE/make_pad.py" "$n" "$tmp/Multiprotocol/ZZ_diag_padding.ino" "$r"
			DISABLE_PROTOCOLS="$disable" "$HERE/build_irx4plus.sh" "$tmp" "$OUT" "$label" "$variant" > /dev/null
			base=$(size_of "$OUT/$label-AETR.bin")
			[ "$base" = "$TARGET" ] && break 2
			[ $(( (TARGET - base) % 16 )) = 0 ] || break
			n=$((n + TARGET - base))
		done
	done
	[ "$base" = "$TARGET" ] || { echo "$label: could not reach $TARGET bytes (got $base)" >&2; exit 1; }
	echo "$label: padding $n bytes in .text, $r in .rodata, file $base bytes"
	cp "$tmp/Multiprotocol/ZZ_diag_padding.ino" "$OUT/$label-ZZ_diag_padding.ino"
}
padded "$KF" diagC-reduced-padded enabled "$REDUCED"
padded "$UP" diagD-upstream-padded asis ""
(cd "$OUT" && sha256sum diag*-AETR.bin && ls -l diag*-AETR.bin | awk '{print $5, $9}')
