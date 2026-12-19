#!/usr/bin/env python3
"""Builds test_rf_transport for every firmware transport variant and radio model and checks the outcome.

Model "CE tied high" is the STM32 module as understood today. The expectations for it are what the model
supports, not hardware results: variants 0 and 2 go silent after their first frame, variants 1 and 3 transmit
every bind period and keep receiving. The other two models show why the first simulation missed the fault.

  rf_transport_matrix.py <repository root> <work dir>
"""
import os
import re
import subprocess
import sys

root, out = sys.argv[1], sys.argv[2]
here = os.path.dirname(os.path.abspath(__file__))
NAMES = {0: "0 original", 1: "1 power down", 2: "2 flush", 3: "3 both"}
MODELS = [("CE tied high", []), ("CE tied high, chip leaves RX on a CONFIG write", ["-DSIM_RX_TO_TX_DIRECT=1"]), ("CE driven by the firmware (first model)", ["-DSIM_CE_CONTROLLED"])]
bad = 0
for mname, flags in MODELS:
    print("model: %s" % mname)
    for fix in range(4):
        exe = os.path.join(out, "rf_%d" % fix)
        subprocess.check_call(["g++", "-std=c++11", "-O2", "-w", "-x", "c++", "-DKF8XX_RF_FIX=%d" % fix] + flags +
                              ["-I", here, "-I", os.path.join(root, "Multiprotocol"), "-o", exe, os.path.join(here, "test_rf_transport.cpp")])
        rows = [dict(kv.split("=") for kv in l.split()) for l in subprocess.check_output([exe], text=True).splitlines()]
        alone = [int(r["aired_alone_5s"]) for r in rows]
        paired = [int(r["paired"]) for r in rows]
        wrong = sum(int(r["bad"]) for r in rows)
        learnt = all(r["id_learnt"] == "1" for r in rows)
        works = min(alone) >= 930 and min(paired) >= 900 and wrong == 0 and learnt
        silent = max(alone) <= 1 and max(paired) == 0
        verdict = "transmits every period" if works else "silent after the first frame" if silent else "MIXED"
        print("  variant %-13s frames in 5 s alone %4d..%-4d paired %4d..%-4d aircraft ID learnt %s  -> %s" % (
            NAMES[fix], min(alone), max(alone), min(paired), max(paired), "yes" if learnt else "no", verdict))
        if not flags:
            expect = "transmits every period" if fix & 1 else "silent after the first frame"
            if verdict != expect:
                print("  FAIL expected: %s" % expect)
                bad += 1
        elif not works:
            print("  FAIL expected every variant to transmit in this model")
            bad += 1
print("start-up times after power down swept: 0, 150, 700, 1500 us")
sys.exit(1 if bad else 0)
