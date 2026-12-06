"""Inspect generic PS1 DMA polygon records; no game-specific asset reconstruction."""
from dataclasses import dataclass
import struct

@dataclass(frozen=True)
class Packet:
    address: int
    next_address: int
    opcode: int
    tpage: int
    clut: int

    @property
    def page_key(self):
        return self.tpage & 0x19f

    @property
    def page_origin(self):
        return (self.tpage & 15) * 64, ((self.tpage >> 4) & 1) * 256

    @property
    def clut_origin(self):
        return (self.clut & 63) * 16, (self.clut >> 6) & 511


def scan_packets(ram):
    """Return structurally plausible records, not proof of GPU submission."""
    if len(ram) % 4 or len(ram) > 0x200000:
        raise ValueError("Expected aligned PS1 main RAM (at most 2 MiB)")
    layouts = {0x24: (7, 4), 0x2c: (9, 4),
               0x34: (9, 5), 0x3c: (12, 5)}
    words = tuple(w[0] for w in struct.iter_unpack('<I', ram))
    result = {}
    for i in range(1, len(words)):
        op = words[i] >> 24
        layout = layouts.get(op & 0xfc)
        if layout is None:
            continue
        n, index = layout
        tag = words[i-1]
        if tag >> 24 != n or i+n > len(words):
            continue
        page, clut = words[i+index] >> 16, words[i+2] >> 16
        if page & ~0x9ff or clut & 0x8000 or (page >> 7) & 3 == 3:
            continue
        address = (i-1)*4
        result[address] = Packet(address, tag & 0xffffff, op, page, clut)
    return result


def direct_links(packets):
    """Only count links between distinct recognized packet addresses."""
    return [(p, packets[p.next_address]) for p in packets.values()
            if p.next_address != p.address and p.next_address in packets]


def summarize_links(packets):
    """Aggregate source records of direct links by normalized page and CLUT."""
    from collections import Counter
    return sorted(Counter((p.page_key, p.clut) for p, _ in direct_links(packets)).items())
