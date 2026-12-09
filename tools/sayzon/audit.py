"""Audit the original SAYZON ZIP. Usage: python3 audit.py capture.zip [records.csv]"""
import csv
import hashlib
import io
import re
import sys
import zipfile
from collections import Counter
from contextlib import ExitStack

PIN = "a0c44e1452b588c91b426453d33d74305b09f8749cd06d82936d834505cf5e27"
RX = re.compile(r"RX:\s*(\d+)us C=(\d+) (.*)")
PACKET = re.compile(r"(?:Enhanced pid=([0-3]) (.*?))?S=([YN]) A= ((?:[0-9A-F]{2} ){5})P\((\d+)\)=\s*(.*)")
BIND = "C7 95 3C BB A5"


def audit(path, output=None):
    with ExitStack() as stack:
        raw = stack.enter_context(open(path, "rb"))
        if hashlib.sha256(raw.read()).hexdigest() != PIN:
            raise ValueError("Unexpected archive SHA-256")
        archive = stack.enter_context(zipfile.ZipFile(raw))
        manifest = dict(line.split("  ", 1)[::-1] for line in
                        archive.read("SHA256SUMS.txt").decode().splitlines())
        inventory = list(csv.DictReader(io.StringIO(archive.read("capture_inventory.csv").decode())))
        members = {"original_uploads/" + row["filename"] for row in inventory}
        if members != manifest.keys() or len(members) != 35:
            raise ValueError("Manifest/inventory mismatch")
        writer = None
        if output:
            writer = csv.writer(stack.enter_context(open(output, "x", newline="")))
            writer.writerow("file line interval_us channel classification pid flag scrambled address length payload raw_detail".split())
        counts = Counter()
        packets = Counter()
        for row in inventory:
            name = row["filename"]
            member = "original_uploads/" + name
            data = archive.read(member)
            if hashlib.sha256(data).hexdigest() != manifest[member]:
                raise ValueError(member)
            if row["classification"] != "raw-RX-capture":
                continue
            for number, line in enumerate(data.decode("utf-8-sig").splitlines(), 1):
                match = RX.fullmatch(line.strip())
                if not match and "RX:" not in line:
                    continue
                interval, channel, detail = match.groups() if match else ("", "", line)
                fields = [""] * 6
                packet = PACKET.fullmatch(detail)
                kind = "bad-crc" if detail == "Bad CRC" else "unparsed"
                if packet:
                    pid, flag, scrambled, address, length, payload = packet.groups()
                    address = address.strip()
                    fields = [pid, (flag or "").strip(), scrambled, address, length, payload]
                    if re.fullmatch(r"(?:[0-9A-F]{2}(?: [0-9A-F]{2})*)?", payload) and len(payload.split()) == int(length):
                        kind = "enhanced" if pid is not None else "standard"
                        key = payload if kind == "enhanced" and (address == BIND or int(length) <= 1) else "*"
                        packets[kind, channel, address, length, key] += 1
                counts[kind] += 1
                if writer:
                    writer.writerow([name, number, interval, channel, kind, *fields, detail])
        print("classification", dict(sorted(counts.items())))
        for key, count in sorted(packets.items()):
            print(*key, count, sep=" | ")


if __name__ == "__main__":
    audit(*sys.argv[1:])
