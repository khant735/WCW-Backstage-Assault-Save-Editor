import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
import WCWSaveEditor as e

class Baseline(unittest.TestCase):
    def test_crc(self):
        self.assertEqual(e.crc16(b""), 0xFBEA)
        data = bytearray(e.SIZE)
        data[:2] = b"SC"
        fixed = e.repair(data)
        self.assertTrue(all(old == new for _, old, new in e.checksums(fixed)))
        self.assertEqual(fixed[:0x200], data[:0x200])
        self.assertEqual(e.repair(fixed), fixed)
    def test_settings(self):
        data = bytearray(e.SIZE)
        e.set_setting(data, 0, 16)
        self.assertEqual((data[0x204], data[0x208]), (127, 16))
        e.set_wrestler_locked(data, 63, True)
        self.assertEqual(data[0x287], 128)
        e.set_wrestler_locked(data, 63, False)
        self.assertEqual(data[0x287], 0)
    def test_moves(self):
        data = bytearray(e.SIZE)
        e.import_moveset(data, 0, 0)
        original = e.get_moveset(data, 0)
        self.assertEqual(len(original), 310)
        e.set_moveset(data, 0, bytes(308))
        self.assertEqual(e.get_moveset(data, 0)[308:], original[308:])
        data[0x534] = 255
        with self.assertRaises(ValueError):
            e.import_moveset(data, 0, 0)
    def test_raw(self):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder) / "WCWBackstageAssault.sav"
            data = b"SC" + bytes(e.SIZE - 2)
            p.write_bytes(data)
            self.assertEqual(e.load(p), data)
            p.write_bytes(b"SC")
            with self.assertRaises(ValueError):
                e.load(p)
    def test_resources(self):
        self.assertEqual(len(e.roster()), 64)
        self.assertEqual((e.RESOURCE_DIR / "moveset_presets.bin").stat().st_size, 64*310)
        self.assertEqual((e.RESOURCE_DIR / "costume_presets.bin").stat().st_size, 64*4*246)

if __name__ == "__main__":
    unittest.main()
