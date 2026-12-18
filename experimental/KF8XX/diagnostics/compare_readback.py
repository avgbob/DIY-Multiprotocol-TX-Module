#!/usr/bin/env python3
"""Compares a flash read-back of the module with the binary that was flashed, page by page.

  compare_readback.py <flashed .bin> <read-back file> [--readback-base 0x08000000] [--page 1024]

The application starts at 0x08002000 (8 KB bootloader). A read-back of the whole chip starts at 0x08000000,
which is the default. Use --readback-base 0x08002000 for a read-back of the application area only.
The 24-byte signature at the end of the .bin ("multi-x........-........") is written to flash by some tools
and not by others, so it is compared separately.
Exit status 0 when every byte of the image matches.
"""
import argparse
import hashlib

APP = 0x08002000
EEPROM = 0x0801F800

ap = argparse.ArgumentParser()
ap.add_argument("binary")
ap.add_argument("readback")
ap.add_argument("--readback-base", default="0x08000000")
ap.add_argument("--page", type=int, default=1024)
a = ap.parse_args()
img = open(a.binary, "rb").read()
rb = open(a.readback, "rb").read()
base = int(a.readback_base, 16)
sig = img[-24:] if img[-24:-18] == b"multi-" else b""
body = img[:-24] if sig else img
print("binary    %d bytes, sha256 %s" % (len(img), hashlib.sha256(img).hexdigest()))
print("signature %s" % (sig.decode("ascii", "replace") if sig else "none found"))
print("image     0x%08X .. 0x%08X (%d bytes without the signature), EEPROM area starts at 0x%08X" % (APP, APP + len(body) - 1, len(body), EEPROM))
off = APP - base
if off < 0 or off + len(body) > len(rb):
    raise SystemExit("the read-back (%d bytes from 0x%08X) does not cover the image" % (len(rb), base))
got = rb[off:off + len(body)]
bad_pages = []
for p in range(0, len(body), a.page):
    x, y = body[p:p + a.page], got[p:p + a.page]
    if x != y:
        n = sum(1 for i in range(len(x)) if x[i] != y[i])
        first = next(i for i in range(len(x)) if x[i] != y[i])
        kind = "all FF (erased, not written)" if set(y) == {0xFF} else "all 00" if set(y) == {0} else "other content"
        bad_pages.append(p)
        print("DIFF page 0x%08X: %d of %d bytes differ, first at 0x%08X (expected %02X, read %02X), read-back is %s" % (
            APP + p, n, len(x), APP + p + first, x[first], y[first], kind))
tail = rb[off + len(body):off + len(body) + 24]
print("after the image: %s" % ("signature present" if sig and tail == sig else "erased (FF)" if tail and set(tail) == {0xFF} else tail.hex()))
e = rb[EEPROM - base:EEPROM - base + 2048]
if e:
    print("EEPROM area 0x%08X: page status words %s %s" % (EEPROM, e[0:2].hex(), e[1024:1026].hex()))
pages = (len(body) + a.page - 1) // a.page
print("%d of %d pages identical" % (pages - len(bad_pages), pages))
if bad_pages:
    print("first differing page 0x%08X, last 0x%08X; last page of the image is 0x%08X" % (APP + bad_pages[0], APP + bad_pages[-1], APP + (pages - 1) * a.page))
raise SystemExit(1 if bad_pages else 0)
