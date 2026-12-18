#!/usr/bin/env python3
"""Reads mpm-v2 bench capture logs (.log or .log.gz) and prints one line per raw capture:
   <file>#<segment> <sync hex or -> <data hex> <instrument timestamp in us>
The sync bytes configured on the instrument are kept so that the scanner can realign the stream itself.
Usage: corpus_extract.py <file> [<file> ...]"""
import gzip
import os
import sys

for path in sys.argv[1:]:
    op = gzip.open if path.endswith(".gz") else open
    sync, seg = "-", -1
    name = os.path.basename(path).split(".")[0]
    with op(path, "rt", errors="replace") as fh:
        for line in fh:
            p = line.split()
            if len(p) < 4:
                continue
            if p[2] == ">" and p[3] == "sync" and len(p) > 4:
                try:
                    bytes.fromhex(p[4])
                    sync = p[4]
                except ValueError:
                    sync = "-"
            elif p[2] == ">" and p[3] == "rxraw":
                seg += 1
            elif p[2] == "<" and p[3] == "@raw" and len(p) >= 7:
                try:
                    bytes.fromhex(p[6])
                except ValueError:
                    continue
                print("%s#%d" % (name, seg), sync, p[6], p[4])
