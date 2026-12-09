Read all four original Jarrett RAM captures directly. At RAM offset 0x1124d0, 24-byte working records contain filename in first 16 bytes. In all four captures the following record indices and bytes +16..23 are observed:
0 skint701.PUP 0100000b00ff0000
1 boots00D.PUP 0100010b01200000
2 pants211.PUP 0000020b02ff0000
4 kneep203.PUP 0000040b04ff0000
5 kneep203.PUP 0000050b050a0000 (Yellow Trunks ends 05000000)
9 boots20D.PUP 0000090a09000000
10 kneep103.PUP 01000a0a0aff0000
11 kneep103.PUP 01000b0a0bff0000
Byte +16 correlates with known available/absent variants in these records. Do not treat it as a proven loader return flag until the writer is traced. Do not scan 128 working records as if all are active: indices 79 and 94 contain filename remnants with zero metadata. Original FLUFF templates at 0x5dd34 and 0x5dd4d confirmed directly. No renderer changes.