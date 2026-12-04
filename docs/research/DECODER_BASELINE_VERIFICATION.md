# Recovered decoder verification checkpoint
Original decoder ZIP is present at repository root: ea_universal_decoder.zip. Both repositories returned identical Git blob SHA 5254492d9344c750cd880376dca3b25127b08d13. Keep this baseline unchanged.

## Historical results recovered from earlier conversations (not rerun here)
- RefPack: 5955/5955 real resources; 7814005 compressed bytes, 40042032 decoded bytes. Commands 00–7F short, 80–BF medium, C0–DF long, E0–FB literal, FC–FF terminal. Overlap verification evidence outstanding.
- Huffman: 30/31 FB, delta 32/33 FB, double delta 34/35 FB. See earlier compression ledger.
- BPE: 46/47 FB; 0x80065D84 decoder, 0x80065D00 expansion helper; 7/7 native/MIPS comparisons reported; combined Huffman/BPE 16/16.
- RLE: 4A FB and 4A 31; 0x80066BE0–0x80066DE8; 131 instructions reconstructed, 16/16 comparisons reported. Dispatcher mapping outstanding.
- DXT1-style: 0x800675C8 outer routine; 1000/1000 block comparisons reported; coefficients 43690 and 21846, shift 16; dimensions 4x4–128x128 tested. 18/19 FB association experimental; actual asset usage unconfirmed.
- Size reader 0x80065C04; RefPack 0x80066EF8; dispatcher 0x80065AE0.
- Compact BIG C0 FB; native archive routines 0x80071440, 0x800714A8, 0x80071520, 0x80071940, 0x80070980, 0x800716DC–0x800718CC. Historical findings: variable-width big-endian reads, relative payload offsets, nested base-relative addressing.
- Additional header candidates 4B FB, 18/19 FB; do not assume routing without source evidence.

## Remaining recovery
ea_compression_tests.py, audit_payloads.py, WCW_payload_audit.csv, WCW_recursive_archive_inventory.csv, original MIPS comparison harnesses, encoder/recompression tests. Recover rather than repeat. ZIP contains reported seven source/test files; archive contents not independently inspected in this checkpoint. Do not claim encoder completion or native asset coverage for synthetic tests.
