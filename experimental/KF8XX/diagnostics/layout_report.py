#!/usr/bin/env python3
"""Flash layout of a build, from its ELF and .bin: sections, protocol table, what sits in the last pages.

  layout_report.py <label> <file.elf> <file.bin> [<nm> <objdump>]
"""
import subprocess
import sys

label, elf, binf = sys.argv[1:4]
nm = sys.argv[4] if len(sys.argv) > 4 else "arm-none-eabi-nm"
od = sys.argv[5] if len(sys.argv) > 5 else "arm-none-eabi-objdump"
APP, EEPROM, PAGE = 0x08002000, 0x0801F800, 1024
img = open(binf, "rb").read()
sec = {}
for l in subprocess.check_output([od, "-h", elf], text=True).splitlines():
    p = l.split()
    if len(p) >= 6 and p[0].isdigit():
        sec[p[1]] = (int(p[2], 16), int(p[3], 16), int(p[4], 16))  # size, vma, lma
syms = []
for l in subprocess.check_output([nm, "-n", "-S", "-C", elf], text=True).splitlines():
    p = l.split(None, 3)
    if len(p) == 4 and len(p[1]) == 8:
        try:
            syms.append((int(p[0], 16), int(p[1], 16), p[2], p[3]))
        except ValueError:
            pass
by = {s[3]: s for s in syms}
end = APP + len(img)
print("## %s" % label)
print("| Item | Value |\n|---|---|")
print("| .bin size | %d bytes, of which 24 are the signature `%s` |" % (len(img), img[-24:].decode("ascii", "replace")))
print("| Image range | 0x%08X .. 0x%08X |" % (APP, end - 1))
print("| Free below the EEPROM area (0x%08X) | %d bytes |" % (EEPROM, EEPROM - end))
for n in (".text", ".data", ".rodata"):
    s = sec[n]
    print("| %s | %d bytes in flash at 0x%08X .. 0x%08X |" % (n, s[0], s[2], s[2] + s[0] - 1))
mp = by.get("multi_protocols")
if mp:
    a = mp[0] - sec[".rodata"][1] + sec[".rodata"][2]
    off = a - APP
    n = 0
    while img[off + 19 * n] != 0xFF and n < 200:
        n += 1
    print("| `multi_protocols` | 0x%08X .. 0x%08X, %d bytes, %d protocols before the end marker |" % (a, a + mp[1] - 1, mp[1], n))
    print("| Flash pages holding the table | %s |" % ", ".join("0x%08X" % (APP + PAGE * k) for k in range((a - APP) // PAGE, (a + mp[1] - 1 - APP) // PAGE + 1)))
pad = by.get("diag_pad")
if pad:
    print("| Padding `diag_pad` | 0x%08X .. 0x%08X, %d bytes, inside .text |" % (pad[0], pad[0] + pad[1] - 1, pad[1]))
else:
    print("| Padding | none |")
if "diag_pad_ro" in by:
    print("| Padding `diag_pad_ro` | 0x%08X, %d bytes, inside .rodata |" % (by["diag_pad_ro"][0], by["diag_pad_ro"][1]))
last = APP + ((len(img) - 1) // PAGE) * PAGE
for pg in (last - PAGE, last):
    inside = [s for s in syms if s[0] < pg + PAGE and s[0] + s[1] > pg and 0x08000000 <= s[0] < 0x08020000]
    inside.sort(key=lambda s: -min(s[0] + s[1], pg + PAGE) + max(s[0], pg))
    print("| Page 0x%08X holds | %s |" % (pg, ", ".join("`%s` (%d)" % (s[3].split("(")[0], min(s[0] + s[1], pg + PAGE) - max(s[0], pg)) for s in inside[:6])))
vt = int.from_bytes(img[0:4], "little"), int.from_bytes(img[4:8], "little")
print("| Vector table | initial stack 0x%08X, reset 0x%08X |" % vt)
print()
