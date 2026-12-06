"""Synthetic regressions for generic PS1 texture addressing."""
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'src'))
from WCWSaveEditor import PSXTextureVRAM


class TextureAddressingTests(unittest.TestCase):
    def setUp(self):
        self.vram = PSXTextureVRAM()

    def test_overlapping_8bit_pages_and_independent_palettes(self):
        # Adjacent pages advance 64 words, equivalent to 128 8-bit texels.
        self.vram.upload(576, 300, 1, 1, [0x0201])
        self.vram.upload(0, 10, 3, 1, [0, 0x001f, 0x03e0])
        self.vram.upload(0, 11, 3, 1, [0, 0x7c00, 0x7fff])
        a, b = 0x98, 0x99
        p, q = 10 << 6, 11 << 6
        self.assertEqual(self.vram.sample(a, p, 128, 44), 0x001f)
        self.assertEqual(self.vram.sample(b, p, 0, 44), 0x001f)
        self.assertEqual(self.vram.sample(b, p, 1, 44), 0x03e0)
        self.assertEqual(self.vram.sample(b, q, 0, 44), 0x7c00)
        self.assertEqual(self.vram.sample(b | 0x20, q, 1, 44), 0x7fff)

    def test_4bit_nibbles(self):
        self.vram.upload(0, 0, 1, 1, [0x4321])
        self.vram.upload(0, 1, 5, 1, [0, 10, 20, 30, 40])
        self.assertEqual([self.vram.sample(0, 64, u, 0) for u in range(4)],
                         [10, 20, 30, 40])

    def test_direct_color_and_reserved_depth(self):
        self.vram.upload(64, 256, 1, 1, [0x1234])
        self.assertEqual(self.vram.sample(0x111, 0, 0, 0), 0x1234)
        with self.assertRaises(ValueError):
            self.vram.sample(0x180, 0, 0, 0)
