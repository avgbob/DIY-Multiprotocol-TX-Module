#!/usr/bin/env python3
"""Build-time generator for isolated F35 XN297 diagnostic variants.

The script is run inside a full checkout by the diagnostic Actions workflow.
It keeps the current XN297 file as the base and replaces only the selected
enhanced TX/RX function. Legacy functions retain the legacy whitening tables
and CRC initialization they were written against.
"""

from pathlib import Path
import re
import sys


def function(text, name):
    marker = re.search(r"(?m)^static .*\b" + re.escape(name) + r"\s*\(", text)
    if not marker:
        raise RuntimeError(f"missing {name}")
    opening = text.find("{", marker.end())
    depth = 0
    for pos in range(opening, len(text)):
        if text[pos] == "{":
            depth += 1
        elif text[pos] == "}":
            depth -= 1
            if depth == 0:
                return marker.start(), pos + 1, text[marker.start():pos + 1]
    raise RuntimeError(f"unterminated {name}")


def legacy_tables(text):
    names = (
        "xn297_scramble",
        "xn297_crc_xorout_scrambled",
        "xn297_crc_xorout",
        "xn297_crc_xorout_scrambled_enhanced",
        "xn297_crc_xorout_enhanced",
    )
    out = []
    for name in names:
        m = re.search(
            r"(?ms)^const\s+uint(?:8|16)_t(?:\s+PROGMEM)?\s+"
            + name
            + r"\s*\[\]\s*=\s*\{.*?\};",
            text,
        )
        if m:
            out.append(m.group(0))
    if len(out) != len(names):
        raise RuntimeError("legacy table set is incomplete")
    return "\n\n".join(out) + "\n"


def replace_function(text, name, replacement):
    start, end, _ = function(text, name)
    return text[:start] + replacement + text[end:]


def make_variant(current, legacy, variant):
    if variant == "current":
        return current
    if variant == "legacy":
        return legacy

    mixed = current
    tables = legacy_tables(legacy)
    mixed = mixed.replace(
        '#include "iface_xn297.h"',
        '#include "iface_xn297.h"\n\n' + tables,
        1,
    )
    if variant in {"legacy-tx", "legacy-tx-timing"}:
        _, _, tx = function(legacy, "XN297_WriteEnhancedPayload")
        mixed = replace_function(mixed, "XN297_WriteEnhancedPayload", tx)
    if variant == "legacy-rx":
        _, _, rx = function(legacy, "XN297_ReadEnhancedPayload")
        mixed = replace_function(mixed, "XN297_ReadEnhancedPayload", rx)
    if variant == "bounded":
        needle = "pcf_size = XN297_unscramble_crc(buffer[0]) >> 1;"
        guard = needle + "\n\tif(pcf_size > len)\n\t\treturn 255;"
        if needle not in mixed:
            raise RuntimeError("current enhanced decoder marker missing")
        mixed = mixed.replace(needle, guard, 1)
    return mixed


def main():
    if len(sys.argv) != 4:
        raise SystemExit("usage: variants.py CURRENT LEGACY VARIANT")
    current = Path(sys.argv[1]).read_text()
    legacy = Path(sys.argv[2]).read_text()
    Path(sys.argv[3]).write_text(make_variant(current, legacy, Path(sys.argv[3]).stem))


if __name__ == "__main__":
    main()

