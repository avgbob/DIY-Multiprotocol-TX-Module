#!/usr/bin/env python3
"""Writes ZZ_diag_padding.ino: N inert bytes kept by the linker, for the flash-footprint diagnostic builds.

The bytes go to their own input section .text.diag_pad, which the linker script places in .text, before the
.data load image and .rodata. Everything after .text therefore moves up by the padding size, exactly as it does
when real code is added. The padding is never executed. One byte of it is read once by a static constructor,
which is what stops --gc-sections from dropping it. Pattern: byte i = (i * 7 + 3) mod 256, so a read-back of the
flash can be checked against it and is never a run of FF or 00.

An optional second number adds that many bytes to .rodata, kept the same way. It is only used when section
alignment stops the .text padding alone from reaching the wanted size.

  make_pad.py <bytes> <output file> [rodata bytes]
"""
import sys

n = int(sys.argv[1])
vals = ",".join(str((i * 7 + 3) & 0xFF) for i in range(n))
r = int(sys.argv[3]) if len(sys.argv) > 3 else 0
ro = "" if not r else """extern const uint8_t diag_pad_ro[%d] __attribute__((used));
const uint8_t diag_pad_ro[%d] = {%s};
static void __attribute__((constructor, used)) diag_pad_ro_keep()
{
	const uint8_t * volatile p = diag_pad_ro;
	volatile uint8_t x = p[0];
	(void)x;
}
""" % (r, r, ",".join(str(0xA5 ^ i) for i in range(r)))
open(sys.argv[2], "w").write("""// DIAGNOSTIC BUILD ONLY - inert padding, see make_pad.py
#define DIAG_PAD_SIZE %d
extern const uint8_t diag_pad[DIAG_PAD_SIZE] __attribute__((section(".text.diag_pad"), used));
const uint8_t diag_pad[DIAG_PAD_SIZE] = {%s};
static void __attribute__((constructor, used)) diag_pad_keep()
{
	const uint8_t * volatile p = diag_pad;	// through a volatile pointer, otherwise the compiler folds the read away
	volatile uint8_t x = p[DIAG_PAD_SIZE - 1];
	(void)x;
}
""" % (n, vals) + ro)
