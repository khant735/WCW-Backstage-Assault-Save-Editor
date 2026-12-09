import argparse
import csv
import hashlib
import pathlib
import struct

def walk(b, root, path="", depth=0):
    if depth >= 16 or b[:4] != b"BIGF":
        raise ValueError("Invalid BIGF or nesting depth")
    _, n, end = struct.unpack_from(">III", b, 4)
    p = 16
    for _ in range(n):
        if p+8 >= end or end > len(b):
            raise ValueError("Invalid directory")
        o, s = struct.unpack_from(">II", b, p)
        z = b.index(0, p+8, end)
        name = b[p+8:z].decode("ascii")
        p = z+1
        if o+s > len(b):
            raise ValueError("Invalid asset span")
        data = b[o:o+s]
        key = path+name
        if data[:4] == b"BIGF":
            yield from walk(data, root, key+"/", depth+1)
        else:
            yield [root, key, name, s, hashlib.sha256(data).hexdigest(), pathlib.Path(name).suffix.lower()]

def main():
    p = argparse.ArgumentParser()
    p.add_argument("directory", type=pathlib.Path)
    p.add_argument("output", type=pathlib.Path)
    a = p.parse_args()
    rows = []
    for root in ("CAW_DATA.BIG", "CAW_PSX.BIG", "COSTUMES.BIG", "MOD3D.BIG"):
        rows.extend(walk((a.directory/root).read_bytes(), root))
    assigned = {r[4] for r in rows if r[0] == "COSTUMES.BIG"}
    with a.output.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["archive","path","filename","stored_bytes","sha256","extension","costume_archive_byte_match"])
        w.writerows(r+[str(r[4] in assigned).lower()] for r in rows)

if __name__ == "__main__":
    main()
