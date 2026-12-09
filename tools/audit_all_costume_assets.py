"""Inventory original BIGF costume archives without extracting copyrighted payloads."""
import argparse
import collections
import csv
import pathlib
import struct
import hashlib

def walk(data, path):
    if data[:4] != b"BIGF":
        raise ValueError("Not BIGF: " + path)
    _, count, end = struct.unpack_from(">III", data, 4)
    if not 16 <= end <= len(data):
        raise ValueError("Invalid directory: " + path)
    pos = 16
    for _ in range(count):
        offset, size = struct.unpack_from(">II", data, pos)
        stop = data.index(0, pos+8, end)
        name = data[pos+8:stop].decode("ascii")
        pos = stop+1
        if offset+size > len(data):
            raise ValueError("Truncated entry: " + name)
        payload = data[offset:offset+size]
        full = path+"/"+name
        if payload[:4] == b"BIGF":
            yield from walk(payload, full)
        else:
            yield full, name, size, hashlib.sha256(payload).hexdigest()

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=pathlib.Path)
    parser.add_argument("output", type=pathlib.Path)
    args = parser.parse_args()
    with args.output.open("w", newline="", encoding="utf-8") as out:
        writer = csv.writer(out)
        writer.writerow(["archive_path","filename","stored_bytes","stored_sha256"])
        for name in ("CAW_DATA.BIG","CAW_PSX.BIG","COSTUMES.BIG"):
            rows = list(walk((args.directory/name).read_bytes(), name))
            writer.writerows(rows)
            print(name, len(rows), dict(collections.Counter(r[1].rsplit(".",1)[-1].lower() for r in rows)))
if __name__ == "__main__":
    main()
