#!/bin/bash
# Reproducible SAYZON F35 V13 firmware build (STM32 4-in-1, MULTI_AIR, serial), AETR / RETA / TAER.
# Same recipe as the published V11 binaries: _MyConfig.h = MULTI_AIR, no PPM/CFLIE/MJXQ, USE_MY_CONFIG on, one
# channel order in _Config.h; arduino-cli 0.32.2 flags for multi4in1:STM32F1:multistm32f103cb (core 1.3.1).
# The recipe is first checked by rebuilding V11 (7c1116f9) and comparing with the released V11 hashes; the script stops
# on any mismatch. Requires the board package and its xpack gcc under $ARDUINO_DATA (default ~/.arduino15), git, python3.
# usage: tools/f35_v13_build/build_v13.sh OUTDIR [V13_COMMIT (default HEAD)]
set -euo pipefail
HERE=$(cd $(dirname $0) && pwd); REPO=$(git -C $HERE rev-parse --show-toplevel); OUT=$(realpath -m $1); REV=${2:-HEAD}
V11=7c1116f9496b3a83a8c61e90e96d82eb38143a68
declare -A V11SHA=([AETR]=c47958a66827f7354a88a8c58f958809302f42d0460d2cdb738d9bc67eafa14d
                   [RETA]=9e90c44d5dc3db10a737f60f23be8c42d18285903061e5b9cd22b2dde6d64525
                   [TAER]=0b8dcb674ad47bd9eb985b4acdc21459e49888ccefe8671cf8ba5d2c7f7460f0)
W=$(mktemp -d); trap 'rm -rf $W' EXIT
mkdir -p $OUT; cp $HERE/{flags.sh,build.sh,merge.py,protos.txt,core_link_order.txt,build_core.sh,fndiff.py} $W/
[ -d $W/core ] || (cd $W && ./build_core.sh >/dev/null)
mk() {  # mk COMMIT ORDER NAME
  local D=$W/sk/$3; mkdir -p $D; git -C $REPO archive $1 Multiprotocol | tar -x -C $D
  printf '#define MULTI_AIR\n#undef ENABLE_PPM\n#undef CFLIE_NRF24L01_INO\n#undef MJXQ_CCNRF_INO\n' > $D/Multiprotocol/_MyConfig.h
  python3 -I - $D/Multiprotocol/_Config.h $2 <<'PY'
import re, sys
p, order = sys.argv[1], sys.argv[2]; s = open(p).read()
s, n = re.subn(r"(?m)^#define (AETR|RETA|TAER|ETAR)\s*$", "#define " + order, s); assert n == 1
s, n = re.subn(r"(?m)^\s*(?://\s*)?#define USE_MY_CONFIG\b[^\n]*", "#define USE_MY_CONFIG", s); assert n == 1
open(p, 'w').write(s)
PY
  (cd $W && ./build.sh $D $W/out/$3 >/dev/null) }
for O in AETR RETA TAER; do
  mk $V11 $O V11_$O; h=$(sha256sum $W/out/V11_$O.bin | cut -d' ' -f1)
  [ "$h" = "${V11SHA[$O]}" ] && echo "V11 $O reproduces the released binary ($h)" || { echo "V11 $O MISMATCH $h"; exit 1; }
done
C=$(git -C $REPO rev-parse $REV); S=$(git -C $REPO rev-parse --short=8 $C)
for O in AETR RETA TAER; do
  mk $C $O V13_$O; cp $W/out/V13_$O.bin $OUT/F35_V13_$O.bin; cp $W/out/V13_$O.elf $OUT/F35_V13_$O.elf; cp $W/out/V13_$O.map $OUT/F35_V13_$O.map
  cp $W/out/V11_$O.elf $OUT/F35_V11_$O.elf
done
(cd $OUT && sha256sum F35_V13_AETR.bin F35_V13_RETA.bin F35_V13_TAER.bin > SHA256SUMS.txt)
{ echo "V13 source commit: $C"; echo "V11 reference commit: $V11 (released hashes reproduced for AETR, RETA, TAER)"
  echo "Recipe: MULTI_AIR, #undef ENABLE_PPM/CFLIE_NRF24L01_INO/MJXQ_CCNRF_INO, USE_MY_CONFIG, channel order per file"
  echo "Toolchain: multi4in1:STM32F1 1.3.1, xpack-arm-none-eabi-gcc 8.3.1-1.4, flags of arduino-cli 0.32.2 (tools/f35_v13_build/flags.sh)"
  for O in AETR RETA TAER; do echo "F35_V13_$O.bin $(stat -c%s $OUT/F35_V13_$O.bin) bytes"; done; } > $OUT/BUILD_PROVENANCE.txt
source $W/flags.sh; export PATH=$(dirname ${GCC}gcc):$PATH
for O in AETR RETA TAER; do echo "== $O: functions differing between V11 and V13 (normalised disassembly)"; python3 -I $W/fndiff.py $W/out/V11_$O.elf $W/out/V13_$O.elf; done > $OUT/FUNCTION_DIFF_V11_V13.txt
cat $OUT/SHA256SUMS.txt $OUT/FUNCTION_DIFF_V11_V13.txt
