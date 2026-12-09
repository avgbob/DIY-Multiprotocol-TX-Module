"""Run from repository root with python3 tools/sayzon/december.py."""
import hashlib
import re
from collections import Counter
from pathlib import Path

from audit import PACKET, RX
from hop_rows import row

for file in sorted(Path("docs/captures/2026-12-09").glob("*.txt")):
    data = file.read_bytes()
    print(file.name, hashlib.sha256(data).hexdigest())
    counts = Counter()
    phases = Counter()
    markers = Counter()
    active = None
    for line in data.decode().splitlines():
        marker = re.fullmatch(r"Channel=(\d+),0x[0-9A-Fa-f]+", line)
        if marker:
            active = int(marker[1])
            continue
        record = RX.fullmatch(line.strip())
        if not record:
            counts["incomplete or other"] += 1
            continue
        interval, channel, detail = record.groups()
        packet = PACKET.fullmatch(detail)
        if not packet:
            counts[detail if detail == "Bad CRC" else "other RX"] += 1
            continue
        pid, _, _, address, length, payload = packet.groups()
        if pid is None or len(payload.split()) != int(length):
            counts["other RX"] += 1
            continue
        ch = int(channel)
        if active is not None:
            markers[ch == active] += 1
        if length == "9" and address.strip() == "55 08 00 B1 FD":
            phases[ch, int(payload.split()[0], 16) % 8] += 1
        else:
            counts[(ch, address.strip(), payload)] += 1
    print("other records", dict(counts))
    print("printed channel matches latest available marker", dict(markers))
    for ch in sorted({ch for ch, phase in phases}):
        print("channel", ch, "sequence low 3 bits", [phases[ch, i] for i in range(8)])

# CRC-8 differential: common prefixes, init and equal-length xorout cancel.
def reverse(byte):
    return int(f"{byte:08b}"[::-1], 2)


def crc_step(byte, poly):
    for _ in range(8):
        byte = ((byte << 1) ^ (poly if byte & 128 else 0)) & 255
    return byte


x, y = 0x92, 0xB1
s, t = 0x14, 0xFD
for rin in (False, True):
    for rout in (False, True):
        diff = reverse(x ^ y) if rin else x ^ y
        target = reverse(s ^ t) if rout else s ^ t
        print("CRC-8 last-byte difference, reversed input/output", rin, rout,
              [hex(p) for p in range(1, 256, 2) if crc_step(diff, p) == target])
a = (t-s) * pow(y-x, -1, 256) % 256
print("affine fit mod 256: multiplier, offset", hex(a), hex((s-a*x) % 256))
print("SGF22 rows", row(8,x), row(8,y))


def suffix(prefix):
    crc = 0
    for byte in prefix:
        crc = crc_step(crc ^ byte, 7)
    return crc


def remainder(prefix):
    dividend = int.from_bytes(prefix, "big") << 8
    while dividend.bit_length() >= 9:
        dividend ^= 0x107 << (dividend.bit_length() - 9)
    return dividend


assert suffix(b"123456789") == 0xF4
for last in range(256):
    prefix = bytes([0x55, 8, 0, last])
    assert suffix(prefix) == remainder(prefix)
for identity, expected in [("080092", s), ("0800b1", t), ("0d0092", None),
                           ("090092", None), ("080192", None), ("6e0092", None)]:
    ident = bytes.fromhex(identity)
    prefix = b"\x55" + ident
    predicted = suffix(prefix)
    if expected is not None:
        assert predicted == expected
    print("observed" if expected is not None else "prediction",
          prefix.hex(" "), f"{predicted:02x}", "row", row(ident[0], ident[2]))
