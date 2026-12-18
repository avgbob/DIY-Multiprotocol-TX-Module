#!/usr/bin/env python3
"""Turns the JSON vectors into the flat text file read by test_kf8xx (stdout)."""
import json
import os
import sys

here = os.path.dirname(os.path.abspath(__file__))
vec = json.load(open(os.path.join(here, "..", "vectors", "reference_vectors.json")))
obs = json.load(open(os.path.join(here, "..", "vectors", "observed_frames.json")))
for v in vec["vectors"]:
    print("V", v["name"], v["plaintext_15b_hex"], v["coded_30b_hex"], v["on_air_36b_hex"])
for f in obs["frames"]:
    print("F", f["kind"], f["plaintext"], f["captured_block_hex"], f["count"])
