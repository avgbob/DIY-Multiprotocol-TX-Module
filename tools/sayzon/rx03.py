"""Enumerate zero-middle candidates and compute follow-up address vectors."""
from collections import Counter
from hop_rows import row


def address(a, m, b):
    prefix = bytes((0x55, a, m, b))
    remainder = int.from_bytes(prefix, 'big') << 8
    while remainder.bit_length() > 8:
        remainder ^= 0x107 << (remainder.bit_length() - 9)
    return prefix + bytes([remainder])


if __name__ == '__main__':
    masks = bytes.fromhex("e3 b1 4b ea 85")
    histogram = Counter()
    candidates = []
    for a in range(256):
        for b in range(256):
            addr = address(a, 0, b)
            if addr[-1] == 1:
                histogram[row(a, b)] += 1
                if row(a, b) == 4 and len(set(addr)) == 5:
                    candidates.append((a,b))
    print("suffix 01 by row", sorted(histogram.items()))
    print("same-row unique-byte controls", len(candidates))
    best = min(candidates, key=lambda pair: ((pair[0]^8).bit_count() +
                                             (pair[1]^0x92).bit_count(), pair))
    for a,m,b in [(8,0,146),(8,1,146),(13,1,146),(9,1,146),(best[0],0,best[1])]:
        addr = address(a,m,b)
        encoded = bytes(x^y for x,y in zip(reversed(addr),masks))
        print(addr.hex(' '), 'row', row(a,b), 'encoded', encoded.hex(' '))
