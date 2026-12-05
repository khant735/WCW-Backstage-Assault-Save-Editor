"""Read-only nested EA BIGF/PUP audit, with optional CAW_PSX cross-check."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct
from caw_portable_audit import refpack, encode
from caw_psx_archive_audit import check_pup


def directory(blob):
    assert blob[:4] == b'BIGF' and len(blob) >= 16
    logical, count, end = struct.unpack_from('>III', blob, 4)
    assert 16 <= end <= len(blob)
    cursor = 16
    rows = []
    for _ in range(count):
        assert cursor + 8 < end
        offset, length = struct.unpack_from('>II', blob, cursor)
        q = blob.index(0, cursor+8, end)
        name = blob[cursor+8:q]
        assert len(name) == 12 and offset+length <= len(blob)
        rows.append((name, offset, length))
        cursor = q+1
    assert cursor == end
    assert logical == end + sum(length for _, _, length in rows)
    return rows, end, logical


def rebuild(blob, member):
    rows, end, logical = directory(blob)
    out = bytearray(b'BIGF'+struct.pack('>III', logical, len(rows), end))
    out.extend(b''.join(struct.pack('>II', offset, length)+name+b'\0'
                        for name, offset, length in rows))
    for name, offset, length in rows:
        pad = (-len(out)) % 8
        assert offset == len(out)+pad
        assert blob[len(out):offset] == bytes(pad)
        out.extend(bytes(pad))
        data = member(name, blob[offset:offset+length])
        assert len(data) == length
        out.extend(data)
    assert out == blob
    return bytes(out)


def audit(blob, reference=None):
    root, _, logical = directory(blob)
    assert len(root) == 64*4
    expected_names = [f'costu{i:02d}{slot}.big'.encode()
                      for i in range(64) for slot in range(4)]
    assert [name for name, _, _ in root] == expected_names
    reference_members = None
    if reference is not None:
        reference_members = {n: reference[o:o+z]
                             for n,o,z in directory(reference)[0]}
    cache = {}
    names = {}
    dimensions = Counter()
    modes = Counter()
    counts = Counter()
    inner_hashes = set()
    decoded_bytes = nested_padding = reference_matches = occurrences = 0

    def pup(name, stored):
        nonlocal occurrences, decoded_bytes, reference_matches
        assert name.endswith(b'.pup') and stored[:2] == b'\x10\xfb'
        if reference_members is not None:
            assert reference_members[name] == stored
            reference_matches += 1
        # Cache by complete original bytes, not filename or a truncated digest.
        if stored not in cache:
            raw = refpack(stored)
            rebuilt, dim, mode = check_pup(raw)
            encoded = encode(rebuilt)
            assert encoded == stored, f'Non-exact compression for {name!r}'
            cache[stored] = (encoded, dim, mode, len(raw))
            if len(cache) % 100 == 0:
                print(f'{len(cache)} distinct exact encodes', flush=True)
        encoded, dim, mode, length = cache[stored]
        assert names.setdefault(name, stored) == stored
        dimensions[dim] += 1
        modes[mode] += 1
        decoded_bytes += length
        occurrences += 1
        return encoded

    def inner(name, stored):
        nonlocal nested_padding
        rows, _, logical = directory(stored)
        counts[len(rows)] += 1
        nested_padding += len(stored)-logical
        inner_hashes.add(sha256(stored).digest())
        return rebuild(stored, pup)

    result = rebuild(blob, inner)
    print('Archives:',len(root)+1,'nested:',len(root),'unique nested:',len(inner_hashes))
    print('PUP occurrences:',occurrences,'distinct streams:',len(cache),'unique filenames:',len(names))
    print('Nested member-count histogram:',dict(sorted(counts.items())))
    print('Dimensions:',dict(sorted(dimensions.items())),'mask modes:',dict(sorted(modes.items())))
    print('Total decoded bytes:',decoded_bytes)
    print('Outer logical bytes:',logical,'physical bytes:',len(blob),'outer padding:',len(blob)-logical)
    print('Nested padding:',nested_padding)
    print('Reference matches:',reference_matches if reference_members is not None else 'not checked')
    print('Original SHA-256:',sha256(blob).hexdigest())
    print('Reconstructed SHA-256:',sha256(result).hexdigest())
    print('PASS: complete independent reconstruction, repeated identical streams reuse verified encodes')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    p.add_argument('--caw-psx',type=Path)
    args = p.parse_args()
    audit(args.archive.read_bytes(),args.caw_psx.read_bytes() if args.caw_psx else None)
