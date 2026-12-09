"""Exhaustive offline check of SGF22_initialize_txid, blob b447e77c."""
from collections import Counter
from itertools import product


def row(a, b):
    value = (a << 8) | b
    if a > 255 - b:
        value -= 1
    return value % 5


if __name__ == "__main__":
    rows = Counter()
    swapped = corrected = 0
    for a, b in product(range(256), repeat=2):
        rows[row(a, b)] += 1
        swapped += row(a, b) != row(b, a)
        corrected += row(a, b) != ((a << 8) | b) % 5
    print("row populations", sorted(rows.items()))
    print("byte-order discriminators", swapped)
    print("overflow-correction discriminators", corrected)
    for a, b in [(8, 146), (13, 146), (9, 146), (109, 146), (110, 146)]:
        print(f"{a:02X} {b:02X}: corrected {row(a,b)}, uncorrected {((a << 8) | b) % 5}")
