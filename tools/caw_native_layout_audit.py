"""Read-only model of FLUFF 800ED760/800ED9B0 archive setup, not a MIPS emulator."""
import struct
import sys
from pathlib import Path
from caw_portable_audit import refpack


def entries(blob):
    if blob[:4] != b'BIGF' or len(blob) < 16:
        raise ValueError('Expected BIGF')
    _, count, end = struct.unpack_from('>III', blob, 4)
    if not 16 <= end <= len(blob):
        raise ValueError('Invalid directory end')
    p = 16
    for _ in range(count):
        if p + 8 >= end:
            raise ValueError('Truncated directory')
        offset, size = struct.unpack_from('>II', blob, p)
        q = blob.index(0, p + 8, end)
        if offset < end or offset + size > len(blob):
            raise ValueError('Invalid entry extent')
        yield blob[p+8:q].decode('latin1'), blob[offset:offset+size]
        p = q + 1


def audit(blob):
    root = dict(entries(blob))
    caw = dict(entries(root['cawbin.big']))
    header, groups, defaults = (caw[n] for n in ('cawhead.bin', 'cawgroup.bin', 'cawcolor.bin'))
    assert len(header) == 20
    roster, slots, group_count, params, flags, param_bytes, stride = struct.unpack_from('<6BH', header)
    assert (roster, slots, group_count, params, flags, param_bytes, stride) == (64, 4, 40, 51, 2, 204, 246)
    assert header[8:] == bytes(12)
    assert len(groups) == 3 * group_count
    # Native pointer table: one 32-bit pointer per group, null for zero parameters.
    # The nested loops advance four bytes per parameter per selection.
    cursor = 0
    spans = []
    for count, n, flag in struct.iter_unpack('3B', groups):
        size = count * n * 4
        spans.append((cursor if n else None, size))
        cursor += size
    assert cursor == len(defaults) == 7144
    assert b''.join(defaults[p:p+n] for p, n in spans if p is not None) == defaults
    # Native lookup uses directory ordinal, not a constructed filename.
    records = list(entries(caw['cawcobin.big']))
    assert len(records) == roster
    allocation = slots * stride
    for i, (name, stored) in enumerate(records):
        assert name == f'cawco{i:03}.bin'
        assert stored[:2] == b'\x10\xfb'
        assert len(refpack(stored)) == allocation
    print(f'{group_count} group pointers: {sum(p is None for p, _ in spans)} null, {sum(p is not None for p, _ in spans)} non-null; {cursor} default bytes')
    print(f'{roster} ordinal lookups; {allocation} bytes per decompressed record; {roster * slots} slots of {stride} bytes')
    print('Group spans (relative to cawcolor.bin):', spans)
    print('PASS: native layout model matches archive; default accessor semantics not certified')


if __name__ == '__main__':
    audit(Path(sys.argv[1]).read_bytes())
