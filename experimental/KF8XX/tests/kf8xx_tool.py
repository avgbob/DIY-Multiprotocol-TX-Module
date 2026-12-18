#!/usr/bin/env python3
"""KF8XX bench helper (host only, standard library). Third implementation of the codec, written from
PROTOCOL_SPECIFICATION.md; `selftest` checks it against every vector of ../vectors.

  kf8xx_tool.py selftest
  kf8xx_tool.py decode <30 or 36 byte hex>            what a capture contains
  kf8xx_tool.py bind <txid hex6> [rxid hex6] [base]   expected bind frame (unpaired without rxid), base channel 52
  kf8xx_tool.py op <txid hex6> <rxid hex6> <throttle hex2> <steering hex2>   expected operational frame
"""
import json
import os
import sys

ADDR = bytes.fromhex("E6E7E7E7E7")


def crc_ccitt(d, c=0xFFFF):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c


def crc_modbus(d):
    c = 0xFFFF
    for b in d:
        c ^= b
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
    return c


def pn9(n):
    l, out = 0x1FF, []
    for _ in range(n):
        out.append(int("{:08b}".format(l & 0xFF)[::-1], 2))
        for _ in range(8):
            l = (l >> 1) | (((l ^ (l >> 5)) & 1) << 8)
    return bytes(out)


def encode(pt):
    bits = [(b >> (7 - i)) & 1 for b in pt for i in range(8)]
    s1 = s2 = 0
    c = []
    for u in bits:
        c += [u ^ s1 ^ s2, u ^ s2]
        s1, s2 = u, s1
    il = []
    for g in range(0, len(c), 16):
        il += [c[g + 4 * r + col] for col in range(4) for r in range(4)]
    by = bytes(sum(il[k + i] << (7 - i) for i in range(8)) for k in range(0, len(il), 8))
    return bytes(a ^ b for a, b in zip(by, pn9(len(by))))


def decode(coded):
    """returns (plaintext, corrected bits)"""
    d = bytes(a ^ b for a, b in zip(coded, pn9(len(coded))))
    bits = [(b >> (7 - i)) & 1 for b in d for i in range(8)]
    dl = []
    for g in range(0, len(bits), 16):
        dl += [bits[g + 4 * col + r] for r in range(4) for col in range(4)]
    inf = 1 << 30
    cost, path = [0, inf, inf, inf], [[], [], [], []]
    for k in range(0, len(dl), 2):
        nc, np_ = [inf] * 4, [None] * 4
        for st in range(4):
            if cost[st] >= inf:
                continue
            s1, s2 = st >> 1, st & 1
            for u in (0, 1):
                e = cost[st] + ((u ^ s1 ^ s2) != dl[k]) + ((u ^ s2) != dl[k + 1])
                ns = (u << 1) | s1
                if e < nc[ns]:
                    nc[ns], np_[ns] = e, path[st] + [u]
        cost, path = nc, np_
    b = min(range(4), key=lambda s: cost[s])
    o = path[b]
    return bytes(sum(o[k + i] << (7 - i) for i in range(8)) for k in range(0, len(o), 8)), cost[b]


def tx_frame(body):
    """body = plaintext bytes 2..11"""
    pt = bytearray(15)
    pt[0] = 0x20
    pt[2:12] = body
    c = crc_modbus(pt[5:12])
    pt[1], pt[12] = c >> 8, c & 0xFF
    c = crc_ccitt(ADDR + bytes(pt[:13]))
    pt[13], pt[14] = c >> 8, c & 0xFF
    return bytes(pt)


def describe(pt, err):
    outer = crc_ccitt(ADDR + pt[:13]) == (pt[13] << 8 | pt[14])
    s = ["plaintext %s  corrected bits %d  outer check %s" % (pt.hex().upper(), err, "ok" if outer else "BAD")]
    if pt[1:3] == b"\xCA\xDE":
        s.append("aircraft frame, ID %s, sum %s" % (pt[3:6].hex().upper(), "ok" if pt[6] == sum(pt[1:6]) & 0xFF else "BAD"))
    else:
        inner = crc_modbus(pt[5:12]) == (pt[1] << 8 | pt[12])
        if all(x <= 83 for x in pt[5:9]) and pt[6] != 0x80:
            s.append("transmitter bind frame, inner check %s, transmitter ID %s, table %s, aircraft field %s" % (
                "ok" if inner else "BAD", pt[2:5].hex().upper(), list(pt[5:9]), pt[9:12].hex().upper()))
        else:
            s.append("transmitter operational frame, inner check %s, operational ID %s, throttle %02X, bytes 6-7 %s, steering %02X, tail %s" % (
                "ok" if inner else "BAD", pt[2:5].hex().upper(), pt[5], pt[6:8].hex().upper(), pt[8], pt[9:12].hex().upper()))
    return "\n".join(s)


def show(pt):
    print("plaintext", pt.hex().upper())
    print("coded    ", encode(pt).hex().upper())
    print("on air   ", (b"\xAA" + ADDR + encode(pt)).hex().upper())


def selftest():
    here = os.path.dirname(os.path.abspath(__file__))
    n = 0
    for v in json.load(open(os.path.join(here, "..", "vectors", "reference_vectors.json")))["vectors"]:
        pt = bytes.fromhex(v["plaintext_15b_hex"])
        assert encode(pt).hex().upper() == v["coded_30b_hex"] and decode(bytes.fromhex(v["coded_30b_hex"])) == (pt, 0)
        n += 1
    for f in json.load(open(os.path.join(here, "..", "vectors", "observed_frames.json")))["frames"]:
        pt = bytes.fromhex(f["plaintext"])
        assert encode(pt).hex().upper() == f["captured_block_hex"] and decode(bytes.fromhex(f["captured_block_hex"])) == (pt, 0)
        if f["kind"] != "receiver":
            assert tx_frame(pt[2:12]) == pt
        n += 1
    print("selftest ok, %d frames" % n)


def main(a):
    if not a or a[0] == "selftest":
        return selftest()
    if a[0] == "decode":
        raw = bytes.fromhex(a[1])
        if len(raw) == 36:
            raw = raw[6:]
        print(describe(*decode(raw)))
    elif a[0] == "bind":
        tx = bytes.fromhex(a[1])
        rx = bytes.fromhex(a[2]) if len(a) > 2 else b"\xED\xED\xED"
        base = int(a[3]) if len(a) > 3 else 52
        show(tx_frame(tx + bytes([base, base + 3, base + 25, base + 29]) + rx))
    elif a[0] == "op":
        tx, rx = bytes.fromhex(a[1]), bytes.fromhex(a[2])
        op = bytes((x + y) & 0xFF for x, y in zip(tx, rx))
        show(tx_frame(op + bytes([int(a[3], 16), 0x80, 0x80, int(a[4], 16), 0x00, 0x20, 0x60])))
    else:
        print(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
