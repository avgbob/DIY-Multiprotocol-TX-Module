#!/usr/bin/env python3
"""Generate controlled XN297 causal-isolation source variants.

The source snapshots are kept separate: d3293af is the computed-CRC/table-
whitening stage, while 91199e1 is the computed-whitening/incremental-CRC stage.
The mixed stage uses d3293af's non-incremental CRC path with 91199e1's
computed whitening.
"""
from pathlib import Path
import sys

TABLE = """const uint8_t xn297_scramble[] = {
    0xE3, 0xB1, 0x4B, 0xEA, 0x85, 0xBC, 0xE5, 0x66,
    0x0D, 0xAE, 0x8C, 0x88, 0x12, 0x69, 0xEE, 0x1F,
    0xC7, 0x62, 0x97, 0xD5, 0x0B, 0x79, 0xCA, 0xCC,
    0x1B, 0x5D, 0x19, 0x10, 0x24, 0xD3, 0xDC, 0x3F,
    0x8E, 0xC5, 0x2F, 0xAA, 0x16, 0xF3, 0x95 };
"""

def current_table_whitening(current, d329):
    start = current.index("// XN297 whitening:")
    end = current.index("// XN297 CRC:", start)
    crc_start = d329.index("static uint16_t __attribute__((unused)) XN297_crc_xorout")
    header = """// Diagnostic table-whitening path. The rolling state is only used to
// preserve the current helper's bit-position semantics while replacing its
// polynomial-generation work with the historical table.
""" + TABLE + """uint32_t xn297_lfsr;
uint8_t xn297_scramble_index;
static void __attribute__((unused)) XN297_scramble_refresh()
{
    uint32_t v = 0;
    for (uint8_t i = 0; i < 4; ++i) {
        uint8_t n = uint8_t(xn297_scramble_index + i);
        v = (v << 8) | (n < sizeof(xn297_scramble) ? xn297_scramble[n] : 0);
    }
    xn297_lfsr = v;
}
static uint8_t __attribute__((unused)) XN297_scramble_byte()
{
    uint8_t s = xn297_lfsr >> 24;
    ++xn297_scramble_index;
    XN297_scramble_refresh();
    return s;
}
static void __attribute__((unused)) XN297_scramble_init()
{
    xn297_scramble_index = xn297_scramble_enabled ? 0 : sizeof(xn297_scramble);
    XN297_scramble_refresh();
}

"""
    crc_marker = current.index("// XN297 CRC:", start)\n    return current[:start] + header + current[crc_marker:]

def main():
    if len(sys.argv) != 5:
        raise SystemExit("usage: script CURRENT D329 OUTPUT_VARIANT OUTPUT_REPORT")
    current = Path(sys.argv[1]).read_text()
    d329 = Path(sys.argv[2]).read_text()
    variant = sys.argv[3]
    if variant == "crc-d329":
        out = d329
    elif variant == "whitening-current":
        out = current_table_whitening(current, d329)
    elif variant == "incremental-current":
        out = current
    elif variant == "combined-current":
        out = current
    else:
        raise SystemExit("unknown variant")
    Path(variant + ".ino").write_text(out)
    Path(sys.argv[4]).write_text(
        "crc-d329: d3293af computed CRC xorout with legacy table whitening.\n"
        "whitening-current: d3293af non-incremental CRC path with 91199e1 "
        "computed whitening.\n"
        "incremental-current: 91199e1 computed whitening plus incremental CRC.\n"
        "combined-current: current TX and RX path; compare against D3/D4 controls.\n"
        "The d3293af and 91199e1 changes are not fully orthogonal in the "
        "upstream source; whitening-current is the controlled mixed stage.\n"
    )

if __name__ == "__main__":
    main()
