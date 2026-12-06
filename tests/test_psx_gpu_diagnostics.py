import struct
import sys
from pathlib import Path
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'src'))
from psx_gpu_diagnostics import scan_packets, direct_links, summarize_links

class TestPacketAudit(unittest.TestCase):
    def test_link_and_address(self):
        def packet(next_addr, page, clut):
            return [7<<24|next_addr, 0x24000000, 0, clut<<16, 0, page<<16, 0, 0]
        ram = struct.pack('<16I', *packet(32,0xb9,0x4060), *packet(0xffffff,0x9a,0x40a0))
        packets = scan_packets(ram)
        self.assertEqual(len(direct_links(packets)),1)
        self.assertEqual(summarize_links(packets), [((0x99, 0x4060), 1)])
        self.assertEqual(packets[0].page_key,0x99)
        self.assertEqual(packets[0].page_origin,(576,256))
        self.assertEqual(packets[0].clut_origin,(512,257))
        self.assertEqual(packets[32].page_origin,(640,256))

    def test_invalid(self):
        with self.assertRaises(ValueError):
            scan_packets(b'123')
        self.assertEqual(scan_packets(bytes(32)), {})
