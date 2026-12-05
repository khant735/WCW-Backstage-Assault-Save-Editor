"""Read-only PS-X EXE metadata and standard CRC-table verification.

No instructions are translated or executed, no game executable is generated,
and no source bytes or assets are exported.
"""
import argparse
from hashlib import sha256, sha1
from pathlib import Path
import struct
import zlib

EXPECTED_SHA = '95c493bbe03038b6d876ee510c6977dd67041a196d8b50211380749dfff9ca37'
HEADER = 0x800


def require(ok, message):
    if not ok:
        raise ValueError(message)


def crc_entry(index):
    for _ in range(8):
        index = (index >> 1) ^ (0xA001 if index & 1 else 0)
    return index


def audit(blob):
    require(len(blob) >= HEADER and blob[:8] == b'PS-X EXE', 'PS-X EXE signature')
    words = struct.unpack_from('<12I', blob, 8)
    _, _, pc, gp, base, size, data_base, data_size, bss_base, bss_size, sp, sp_off = words
    require(words[:2] == (0, 0), 'Unexpected reserved header fields')
    require((base, pc, size, sp) == (0x80010000, 0x80013688, 0x104800, 0x801ffff0),
            'Unexpected executable header values')
    require((gp, data_base, data_size, bss_base, bss_size, sp_off) == (0,)*6,
            'Unexpected optional header values')
    require(size == len(blob)-HEADER and size % HEADER == 0, 'Loaded-image extent')
    require(pc % 4 == 0 and base <= pc < base+size, 'Entry bounds')
    require(base+size <= sp < 0x80200000, 'Stack bounds')
    require(blob[0x38:0x4c] == bytes(0x14), 'Reserved header bytes')
    # Region marker is evidence, not a license check or a generated header.
    end = blob.index(0, 0x4c, HEADER)
    require(blob[0x4c:end].endswith(b'North America area'), 'Unexpected region marker')
    require(not any(blob[end:HEADER]), 'Header padding')
    payload = blob[HEADER:]
    tail = len(payload)-len(payload.rstrip(b'\0'))
    require(tail == 535108, 'Unexpected zero suffix length')
    tail_start = base+size-tail
    # Previously researched overlay extents; verify containment only.
    for name, length in [('FLUFF.OVR', 400552), ('GAME.OVR', 403052)]:
        overlay_base = 0x800B1B20
        require(tail_start <= overlay_base and overlay_base+length <= base+size,
                f'{name} extent outside zero-filled image region')
    def read_va(address, amount):
        require(base <= address and address+amount <= base+size, 'Address outside image')
        start = HEADER+address-base
        return blob[start:start+amount]

    # Compare to independently generated standard reflected CRC-16 values.
    table = [crc_entry(i) for i in range(256)]
    require(read_va(0x80090ec0, 256) == bytes(v & 255 for v in table), 'CRC low-byte table')
    require(read_va(0x80090fc0, 256) == bytes(v >> 8 for v in table), 'CRC high-byte table')
    # Check only the immediate fields of the two previously documented seed loads.
    for address, immediate in [(0x800708a8, 0xfb), (0x800708b4, 0xea)]:
        word, = struct.unpack('<I', read_va(address, 4))
        require(word >> 26 == 9 and (word >> 21) & 31 == 0 and word & 0xffff == immediate,
                f'Seed immediate mismatch at {address:#x}')
    digest = sha256(blob).hexdigest()
    require(digest == EXPECTED_SHA, 'Unexpected original file hash')

    print('Physical bytes:', len(blob))
    print('Header bytes:', HEADER)
    print('Loaded-image bytes:', size)
    print(f'Entry: {pc:#010x}; load: {base:#010x}; exclusive end: {base+size:#010x}; stack: {sp:#010x}')
    print(f'Trailing zero bytes: {tail}; memory start: {tail_start:#010x}')
    print('Both previously mapped overlay extents contained in zero suffix')
    print('CRC low and high tables: 512/512 bytes match standard polynomial A001')
    print('Both documented seed immediate values match')
    print('Original SHA-256:', digest)
    print('Original SHA-1:', sha1(blob).hexdigest())
    print(f'Original CRC32: {zlib.crc32(blob):08x}')
    print('PASS: original identity and bounded static layout; no instruction reconstruction or runtime equivalence')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    audit(parser.parse_args().executable.read_bytes())
