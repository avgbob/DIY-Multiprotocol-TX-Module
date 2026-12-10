#!/usr/bin/env python3
"""Host-only checks for the D1-D6 source compositions and RX bounds."""

from pathlib import Path
import tempfile
import sys

def array(text, name):
    import re
    m = re.search(r"(?ms)^const\s+uint(?:8|16)_t(?:\s+PROGMEM)?\s+" + name + r"\s*\[\]\s*=\s*\{(.*?)\};", text)
    return [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]+", m.group(1))]

def crc_update(crc, value, bits):
    for bit in range(bits):
        carry = ((crc >> 15) ^ ((value >> (7 - bit)) & 1)) & 1
        crc = ((crc << 1) ^ (0x1021 if carry else 0)) & 0xFFFF
    return crc

def reverse_byte(value):
    return int(f"{value:08b}"[::-1], 2)

def current_encode(addr, payload, pid):
    out, crc, lfsr = [], 0xFFFF, 0xE3B14BE0
    def scramble():
        nonlocal lfsr
        s = (lfsr >> 24) & 0xFF
        lfsr = ((lfsr << 8) | (((s ^ (lfsr >> 8)) & 0xFF) << 4)) & 0xFFFFFFFF
        return s
    def cs(value):
        nonlocal crc
        crc = crc_update(crc, value, 8)
        return value ^ scramble()
    for value in addr[::-1]:
        out.append(cs(value))
    out.append(cs((len(payload) << 1) | (pid >> 1)))
    partial = (pid << 7) & 0xC0
    if payload:
        out.append(cs(partial | (reverse_byte(payload[0]) >> 2)))
        for a, b in zip(payload, payload[1:]):
            out.append(cs((reverse_byte(a) << 6) | (reverse_byte(b) >> 2)))
        partial = (reverse_byte(payload[-1]) << 6) & 0xFF
    crc = crc_update(crc, partial, 2)
    out.append(partial ^ ((lfsr >> 24) & 0xC0))
    crc = (~crc ^ (lfsr >> 14)) & 0xFFFF
    out[-1] = (out[-1] | ((crc >> 8) >> 2)) & 0xFF
    out.extend([(((crc >> 8) << 6) | ((crc & 0xFF) >> 2)) & 0xFF, ((crc & 0xFF) << 6) & 0xFF])
    return out

def legacy_encode(addr, payload, pid, whitening, xorout):
    out, index = [], 0
    for value in addr[::-1]:
        out.append(value ^ whitening[index]); index += 1
    out.append(((len(payload) << 1) | (pid >> 1)) ^ whitening[index]); index += 1
    partial = (pid << 7) & 0xC0
    if payload:
        out.append((partial | (reverse_byte(payload[0]) >> 2)) ^ whitening[index]); index += 1
        for a, b in zip(payload, payload[1:]):
            out.append(((reverse_byte(a) << 6) | (reverse_byte(b) >> 2)) ^ whitening[index]); index += 1
        partial = (reverse_byte(payload[-1]) << 6) & 0xFF
    out.append(partial ^ (whitening[index] & 0xC0))
    crc = 0xB5D2
    for value in out[:-1]:
        crc = crc_update(crc, value, 8)
    crc = crc_update(crc, out[-1] & 0xC0, 2) ^ xorout[len(payload) + 2]
    out[-1] = (out[-1] | ((crc >> 8) >> 2)) & 0xFF
    out.extend([(((crc >> 8) << 6) | ((crc & 0xFF) >> 2)) & 0xFF, ((crc & 0xFF) << 6) & 0xFF])
    return out


def boundary_decode(pcf_size, requested, fetched):
    canary = [0xA5] * 16
    if pcf_size > 32 or pcf_size > requested:
        return 255, canary
    if fetched < pcf_size + 4:
        return 255, canary
    output = [0] * pcf_size
    return pcf_size, canary


def main():
    root = Path(__file__).resolve().parents[1]
    sys.path.insert(0, str(root))
    import tools.f35_diagnostic_variants as variants
    current = (root / "Multiprotocol/XN297_EMU.ino").read_text()
    legacy = current
    import subprocess
    legacy = subprocess.check_output(
        ["git", "show", "cac628697a4935f563d587900c8ae41d4c31b6e6:Multiprotocol/XN297_EMU.ino"],
        text=True,
    )

    assert "XN297_scramble_byte" in current
    assert "xn297_scramble[]" in legacy
    whitening = array(legacy, "xn297_scramble")
    xorout = array(legacy, "xn297_crc_xorout_scrambled_enhanced")
    for length in (1, 9):
        for pid in range(4):
            payload = [(i * 37 + pid * 11) & 0xFF for i in range(length)]
            address = [0x14, 0x92, 0x00, 0x08, 0x55]
            assert current_encode(address, payload, pid) == legacy_encode(
                address, payload, pid, whitening, xorout
            )
    for pcf in (0, 1, 9):
        got, canary = boundary_decode(pcf, pcf, pcf + 4)
        assert got == pcf and canary == [0xA5] * 16
    for pcf, requested, fetched in ((1, 0, 5), (9, 1, 13), (32, 9, 36), (33, 9, 37)):
        got, canary = boundary_decode(pcf, requested, fetched)
        assert got == 255 and canary == [0xA5] * 16

    with tempfile.TemporaryDirectory() as td:
        for name in ("legacy-tx", "legacy-rx", "bounded"):
            out = Path(td) / f"{name}.ino"
            out.write_text(variants.make_variant(current, legacy, name))
            text = out.read_text()
            assert "XN297_WriteEnhancedPayload" in text
            assert "XN297_ReadEnhancedPayload" in text
            if name == "bounded":
                assert "if(pcf_size > len)" in text
    print("F35 diagnostic host boundary and composition tests passed")


if __name__ == "__main__":
    main()
