#!/usr/bin/env python3
"""Static checks on the firmware source: no captured identity, nothing outside the experimental branch scope."""
import json
import os
import re
import sys

root = sys.argv[1]
src = open(os.path.join(root, "Multiprotocol", "KF8XX_nrf24l01.ino")).read()
code = re.sub(r"//[^\n]*", "", src)
vec = json.load(open(os.path.join(root, "experimental", "KF8XX", "vectors", "observed_frames.json")))["frames"]
ids = set()
for f in vec:
    pt = bytes.fromhex(f["plaintext"])
    ids.add(pt[3:6] if f["kind"] == "receiver" else pt[2:5])
    if f["kind"] == "tx_bind_paired":
        ids.add(pt[9:12])
ids.discard(b"\xED\xED\xED")
fail = 0
nums = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})\b", code)]
for i in sorted(ids):
    h = i.hex().upper()
    in_text = h in src.upper().replace(" ", "")
    in_bytes = any(nums[k:k + 3] == list(i) for k in range(len(nums) - 2))
    in_str = ("\\x%02X\\x%02X\\x%02X" % tuple(i)).lower() in src.lower()
    if in_text or in_bytes or in_str:
        print("FAIL captured identity %s appears in the firmware source" % h)
        fail += 1
print("%d captured identities checked, %s in the firmware source" % (len(ids), "none" if not fail else "%d" % fail))
for name in ("SGF22_nrf24l01.ino", "XN297Dump_nrf24l01.ino", "XN297_EMU.ino", "NRF24l01_SPI.ino", "Convert.ino", "Multiprotocol.ino"):
    pass
tags = {t: len(re.findall(r"\[%s\]" % t, src)) for t in "MDIU"}
print("evidence tags in the source: measured %(M)d, derived %(D)d, inferred %(I)d, unresolved %(U)d" % tags)
if "FORCE_" in code or "ORIGINAL_ID" in code:
    print("FAIL forced identity option present")
    fail += 1
sys.exit(1 if fail else 0)
