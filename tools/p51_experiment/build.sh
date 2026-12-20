#!/bin/bash
# Local AETR build only, isolated from the production sketch.
set -euo pipefail
cd "$(dirname "$0")"
: "${ARDUINO_DATA:?Provide absolute path with pinned packages}"
out=$(realpath -m "$1")
[[ ! -e "$out" ]] || { echo "Choose a fresh output directory"; exit 1; }
bash test.sh
w=$(mktemp -d)
echo "Build directory $w"
cp ../f35_v13_build/{build.sh,build_core.sh,flags.sh,core_link_order.txt,protos.txt,merge.py} "$w/"
(cd "$w" && bash build_core.sh)
for flavor in reference candidate; do
  sk=$w/$flavor
  if [[ $flavor == reference ]]; then
    mkdir "$sk"
    git -C ../.. archive 53c42b2f966a2da331934122c1468aa903e4e169 Multiprotocol | tar -x -C "$sk"
  else
    python3 stage.py "$sk"
  fi
  printf '#define MULTI_AIR\n#undef ENABLE_PPM\n#undef CFLIE_NRF24L01_INO\n#undef MJXQ_CCNRF_INO\n' > "$sk/Multiprotocol/_MyConfig.h"
  sed -i 's@^//#define USE_MY_CONFIG$@#define USE_MY_CONFIG@' "$sk/Multiprotocol/_Config.h"
  grep -qx '#define AETR' "$sk/Multiprotocol/_Config.h"
  (cd "$w" && bash build.sh "$sk" "$w/out/$flavor")
  if [[ $flavor == reference ]]; then
    echo "c47958a66827f7354a88a8c58f958809302f42d0460d2cdb738d9bc67eafa14d  $w/out/reference.bin" | sha256sum -c -
  fi
done
mkdir -p "$out"
cp "$w/out/candidate.bin" "$out/P51_EXPERIMENTAL_UNVALIDATED_AETR.bin"
(cd "$out" && sha256sum *.bin | tee SHA256SUMS.txt && wc -c *.bin)
