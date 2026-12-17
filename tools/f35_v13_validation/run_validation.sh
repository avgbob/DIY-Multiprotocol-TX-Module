#!/bin/bash
# SAYZON F35 V13 host validation. Builds the harness twice (V11 53c42b2f and V13 = this checkout) with ASan/UBSan
# and runs: the 2^24 identity sweep, the 65536 generator identities, re-initialisation, the mandatory identity table and
# the V11/V13 packet-stream comparison for all six SGF22 sub protocols.  usage: run_validation.sh OUTDIR
set -euo pipefail
HERE=$(cd $(dirname $0) && pwd); REPO=$(git -C $HERE rev-parse --show-toplevel); OUT=$(realpath -m $1); mkdir -p $OUT
W=$(mktemp -d); trap 'rm -rf $W' EXIT
git -C $REPO show 53c42b2f966a2da331934122c1468aa903e4e169:Multiprotocol/SGF22_nrf24l01.ino > $W/SGF22_V11.ino
F="-O2 -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Werror -I$HERE/stub"
g++ $F -DSGF22_SRC="\"$W/SGF22_V11.ino\"" $HERE/sgf22_host.cpp -o $W/h11
g++ $F -DV13 -DSGF22_SRC="\"$REPO/Multiprotocol/SGF22_nrf24l01.ino\"" $HERE/sgf22_host.cpp -o $W/h13
{ echo "V13 source: $(git -C $REPO rev-parse HEAD) ($(git -C $REPO diff --quiet HEAD -- Multiprotocol && echo clean || echo MODIFIED))"
  echo "compiler: $(g++ --version | head -1); sanitizers: address, undefined"
  $W/h13 exhaustive; $W/h13 generator; $W/h13 reinit
  python3 -I $HERE/validate_table.py $W/h13 $OUT/IDENTITY_TABLE_VALIDATION.md
  python3 -I $HERE/compare_v11_v13.py $W/h11 $W/h13 $OUT; } 2>&1 | tee $OUT/VALIDATION_RESULTS.txt
