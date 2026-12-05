"""Read-only diagnostic of the default accessor's observed branch and byte offset.

The instruction words are from generated/overlays_static_0001.c; this is a
static comparison against serialized defaults, not an emulator or editor patch.
"""
import struct
import sys
from pathlib import Path
from caw_native_layout_audit import entries


def audit(blob):
    caw = dict(entries(dict(entries(blob))['cawbin.big']))
    groups = list(struct.iter_unpack('3B', caw['cawgroup.bin']))
    defaults = caw['cawcolor.bin']
    cursor = valid = nonzero = zero = 0
    example = None
    for group, (selections, parameters, _) in enumerate(groups):
        for selection in range(selections):
            for parameter in range(parameters):
                offset = cursor + 4 * (selection * parameters + parameter)
                stored = defaults[offset:offset+4]
                assert len(stored) == 4
                # 800EDD5C SLTU tests parameters < (a3 & 255).
                # 800EDD64 BEQ skips the reads when that predicate is false.
                assert not parameters < parameter
                valid += 1
                if stored != bytes(4):
                    nonzero += 1
                    if example is None:
                        example = (group, selection, parameter, offset, stored.hex())
                else:
                    zero += 1
        cursor += selections * parameters * 4
    assert cursor == len(defaults)
    assert valid == len(defaults) // 4 == 1786
    print(f'{valid} conventional in-range tuple indices: none enters native accessor read branch')
    print(f'{nonzero} stored nonzero tuples differ from the zero fallback; {zero} already zero')
    print('First nonzero example (group, selection, parameter, byte offset, tuple hex):', example)
    print('Native read branch, if entered: group_base + (a2 & 255) * parameter_count bytes; no a3 contribution')
    print('Static diagnostic only: caller group/count mapping and runtime behavior not validated.')


if __name__ == '__main__':
    audit(Path(sys.argv[1]).read_bytes())
