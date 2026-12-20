#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
w=$(mktemp -d)
echo "Temporary tests in $w"
python3 stage.py "$w/exp"
v=$(realpath ../f35_v13_validation)
src=$w/exp/Multiprotocol/SGF22_nrf24l01.ino
flags=(-std=c++11 -O2 -Wall -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -DV13 -I"$v/stub")
sed -e 's/XN297_IsPacketSent() { return true;/XN297_IsPacketSent() { return txDone;/' -e 's/if(plane_mode != 1)/if(sub_protocol==6) return true; if(plane_mode != 1)/' "$v/sgf22_host.cpp" > "$w/instrumented.cpp"
g++ "${flags[@]}" -I"$w" -DSGF22_SRC="\"$src\"" harness.cpp -o "$w/p51"
"$w/p51" > "$w/timeline.csv"
echo "candidate tests passed"
python3 reader_test.py "$w"
g++ "${flags[@]}" "$w/reader.cpp" -o "$w/reader"
"$w/reader"
echo "R2 ACK, 51 and rejection checks passed"
for mode in original staged; do
  path=$src
  if [[ $mode == original ]]; then path=$(realpath ../../Multiprotocol/SGF22_nrf24l01.ino); fi
  printf "%s\n" "#define SGF22_P51 6" "#include \"$v/sgf22_host.cpp\"" > "$w/trace.cpp"
  if [[ $mode == staged ]]; then echo "static uint8_t P51_read(uint8_t*, uint8_t) {abort();}" >> "$w/trace.cpp"; fi
  g++ "${flags[@]}" -DSGF22_SRC="\"$path\"" "$w/trace.cpp" -o "$w/$mode"
done
for sub in {0..5}; do
  for bind in 0 1; do
    for mode in original staged; do "$w/$mode" trace "$sub" 0814 "$bind" 2400 > "$w/$mode.trace"; done
    cmp "$w/original.trace" "$w/staged.trace"
  done
done
echo "12 unchanged traces"
"$w/staged" exhaustive
"$w/staged" generator
"$w/staged" reinit
python3 -B compare.py "$w/timeline.csv" > "$w/comparison.txt"
if [[ ${1:-} == --record ]]; then
  cp "$w"/{comparison.txt,timeline.csv,handoff.csv,counts.txt} .
else
  cmp comparison.txt "$w/comparison.txt"
  cmp timeline.csv "$w/timeline.csv"
  cmp counts.txt "$w/counts.txt"
  cmp handoff.csv "$w/handoff.csv"
fi
echo "stock comparison passed"
