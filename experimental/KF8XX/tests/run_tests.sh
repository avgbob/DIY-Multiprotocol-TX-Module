#!/usr/bin/env bash
# Builds and runs every host test of KF8XX. Simulation only: no radio, no hardware.
# The main suite runs the corrected RF transport (KF8XX_RF_FIX=3, set in harness.h). The firmware default is still 0.
#   run_tests.sh [output dir]
# Optional: RC_PROTOCOL_LAB=<checkout of avgbob/RC-Protocol-Lab at e442fa7> also re-decodes the raw captures.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../.." && pwd)
OUT=${1:-$(mktemp -d)}; mkdir -p "$OUT"
python3 -I "$HERE/gen_data.py" > "$OUT/data.txt"
rc=0
for ORDER in AETR TAER RETA; do
	g++ -std=c++11 -O2 -Wall -Wno-unused-function -x c++ -DKF8XX_TEST_ORDER -D$ORDER -I "$HERE" -I "$ROOT/Multiprotocol" -o "$OUT/test_kf8xx_$ORDER" "$HERE/test_kf8xx.cpp"
	echo "== channel order $ORDER"
	"$OUT/test_kf8xx_$ORDER" "$OUT/data.txt" "$OUT/results_$ORDER.json" > "$OUT/results_$ORDER.txt" || rc=1
	tail -1 "$OUT/results_$ORDER.txt"
done
echo "== RF transport variants against the radio models"
python3 -I "$HERE/rf_transport_matrix.py" "$ROOT" "$OUT" | tee "$OUT/rf_transport_matrix.txt" || rc=1
echo "== bench helper self test"
python3 -I "$HERE/kf8xx_tool.py" selftest | tee "$OUT/tool_selftest.txt" || rc=1
echo "== static checks"
python3 -I "$HERE/static_checks.py" "$ROOT" | tee "$OUT/static_checks.txt" || rc=1
echo "== mutation check"
python3 -I "$HERE/mutation_check.py" "$ROOT" "$OUT" | tee "$OUT/mutation_check.txt" || rc=1
if [ -n "${RC_PROTOCOL_LAB:-}" ]; then
	echo "== raw capture re-decode"
	g++ -std=c++11 -O2 -Wall -Wno-unused-function -I "$HERE" -o "$OUT/corpus_scan" "$HERE/corpus_scan.cpp"
	python3 -I "$HERE/corpus_extract.py" "$RC_PROTOCOL_LAB"/hopdiag-ng/tests/acceptance_corpus/*/sources/*.gz | "$OUT/corpus_scan" > "$OUT/corpus_scan.txt"
	python3 -I "$HERE/corpus_compare.py" "$OUT/corpus_scan.txt" | tee "$OUT/corpus_compare.txt" || rc=1
fi
exit $rc
