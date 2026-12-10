#!/usr/bin/env bash
# Run from a clean disposable source checkout. Arguments: target order output-directory.
set -eu
target=$1 order=$2 out=$(realpath -m "$3")
mkdir -p "$out"
src=$(mktemp -d)
trap 'rm -rf "$src"' EXIT
git archive HEAD | tar -x -C "$src"
git rev-parse HEAD > "$out/source"
cd "$src"
chmod +x buildroot/bin/*  # Mirrors main.yml preparation.
export PATH="$PWD/buildroot/bin:$PATH"
board=multi4in1:STM32F1:multistm32f103cb:debug_option=none
case "$target" in
  standard) script=4in1_no_debug;;
  five) script=5in1;;
  tlite) script=tlite;;
  t18) script=t18int; board=multi4in1:STM32F1:multi5in1t18int;;
  *) exit 2;;
esac
# Execute the first AIR release recipe's configuration operations verbatim.
sed '/^buildMulti;/,$d' "buildroot/bin/build_release_stm32f1_$script" > configure
MULTI_VERSION=$(cat "$out/source")
source configure
case "$order" in TAER|RETA) opt_replace AETR "$order";; AETR) ;; *) exit 2;; esac
cp Multiprotocol/_Config.h "$out"
printf '%s\n' "$board" > "$out/fqbn"
arduino-cli version > "$out/versions"
arduino-cli core list >> "$out/versions"
prefix=$(find "${ARDUINO_DIRECTORIES_DATA:-$HOME/.arduino15}/packages/multi4in1/tools/xpack-arm-none-eabi-gcc/8.3.1-1.4" -name arm-none-eabi-nm | head -1)
prefix=${prefix%nm}
"${prefix}gcc" --version >> "$out/versions"
rc=0
arduino-cli compile -v -b "$board" --build-path "$out/build" Multiprotocol > "$out/compile.log" 2>&1 || rc=$?
echo "$rc" > "$out/status"
elf="$out/build/Multiprotocol.ino.elf"
if [[ -s "$elf" ]]; then
  "${prefix}size" -A "$elf" > "$out/sections"
  "${prefix}nm" -S --size-sort --radix=d "$elf" > "$out/symbols"
  "${prefix}nm" -SC --size-sort --radix=d "$elf" > "$out/demangled"
  "${prefix}objdump" -dC "$elf" > "$out/disassembly"
  "${prefix}readelf" -WSs "$elf" > "$out/readelf"
fi
exit "$rc"
