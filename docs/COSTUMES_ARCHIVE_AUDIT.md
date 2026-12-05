# COSTUMES.BIG audit — 2026-12-05

Scope: supplied USA SLUS-01274 archive and cross-reference with supplied CAW_PSX.BIG. No game assets committed.

## Exact round trip

- Physical size 5449804 bytes; outer BIGF declared logical size 5448774 bytes; 1030 bytes of outer zero alignment padding.
- Original and independently reconstructed SHA-256: `8d9b7943dc587358de09915fc3531ec49ae0ec0fc08e5bdd25f3319b4fce64dc`.
- 256 nested BIGF archives, 64 groups x 4 slots, directory names exactly costu000.big through costu633.big in order (decimal group*10+slot, not a contiguous 0–255 filename sequence). 166 distinct nested archive contents.
- 4241 PUP occurrences, 863 distinct filenames and 863 distinct complete stored byte streams. Every entry starts with RefPack 10 FB. No other leaf format. Decoded bytes including repetitions: 28559952.
- Every one of the 863 distinct streams was independently decoded, parsed as PUP, serialized and re-encoded exactly; the identical input bytes of repeated occurrences reuse a verified encoded result. All 4241 occurrences and all 257 BIGF containers independently reconstruct byte-for-byte. Alignment is generated as zero-filled 8-byte padding; 14861 bytes nested padding plus 1030 outer padding. All directory records and order preserved. Logical size excludes padding.
- All 4241 stored PUP occurrences are byte-for-byte equal to the corresponding unique same-named entry of CAW_PSX.BIG (SHA-256 cee52f3f72df8d7f6d20d2d10abfb88a728864449038e0a6c9b505d5e24bb297). No same-name differing payload. This confirms previous cross-archive observations with the original supplied bytes and extends them with full independent round-trip validation.

| PUP dimensions | Occurrences |
| --- | ---: |
| 32x128 | 1323 |
| 64x64 | 1159 |
| 64x96 | 871 |
| 64x128 | 888 |

All PUP records satisfy the same structural layout as CAW_PSX.BIG (see CAW_PSX_ARCHIVE_AUDIT.md): mask wrapper 0x310, embedded SHPP/GIMX, indexed pixels starting 0x340, 16-byte palette header and 512-byte palette. Declared mask modes 0:333, 1:3339, 2:477, 3:92. Native rendering/recolor semantics not certified.

## Duplicate directory names and Save Editor regression

163 of 256 nested costume containers contain repeated entry names. 455 occurrences beyond the first; 3786 filename occurrences counted once per container. Example costu010.big has repeated elbwp005.pup, elbwp105.pup, kneep006.pup and kneep106.pup. This is legal in the supplied archive. Duplicate values are identical to each other, but deleting occurrences changes ordinals, directory count, offsets and file bytes. Do not convert nested directory rows into a unique-name dictionary for round trips.

Save Editor source src/WCWSaveEditor.py already supports ordered duplicates in big_entries(data,occurrences=True), and its resource_children and original texture binding paths use that mode. The Model Inventory CSV exporter previously called the strict dictionary mode on every nested BIGF, rejecting 163 valid nested archives. Narrow fix: use ordered occurrence mode in inventory scan, append #2/#3 etc. to repeated paths (first occurrence label unchanged). No change to core parser, save writing, or renderer. See Save Editor commit 54d0c698f05f30c8575e880e3e8f2eeb53bc626d and regression test tools/costumes_inventory_regression.py.

Tested actual scanner functions extracted from source (no GUI): old 1565 rows including 163 errors, 1145 PUP rows; fixed 4498 rows (root + 256 child archives + 4241 PUPs), 4498 unique paths, zero errors. Synthetic duplicate-name fixture also passes. Entire patched source passes Python compilation. Windows GUI and release build not tested.

## Native slot selection (static)

Preserved earlier research rather than treating it as newly discovered. Prior raw FLUFF strings at offsets 0x86E0 (costumes.big) and 0x86F0 (costu%03d.big) map to 0x800BA200 and 0x800BA210 using the established raw overlay load base 0x800B1B20. Raw overlay is not supplied in this turn; associations rely on earlier analysis.

- Reopened RECOMP generated/overlays_static_0001.c from lines 581000–584362. 800E90F4 masks a0 and a1 to bytes at 800E90F8 and 800E9114. Shifts/add at 800E90FC–9104 calculate 10*first byte; 800E911C adds slot byte. The result is compared against cached selection at 80112294.
- 800E9160–9168 loads address 800BA200 and calls 8001693C; 800E9170–917C loads 800BA210 and passes computed number to 80058940; 800E9184 calls 80071F78 with formatted name, stores result at 801124C0 and selection at 80112294. This confirms the costume filename formula from actual generated instructions.
- Reopened 800ED624 (generated lines 638489 onward). 800ED634 and 800ED640 mask both inputs, 800ED648 calls 800E90F4 with them, then 800ED66C invokes 800ED9B0 with the same low-byte group and slot to load the serialized costume preset from CAW_DATA.BIG. This links texture archive selection to the native preset conversion path. It does not establish roster label mapping, material assignments, or masks at runtime.
- Native generic BIG directory and RefPack functions previously traced: 80071520, 8007173C/8007178C, 800718CC, 80065AE0, 80065C04, 80066EF8. No original MIPS execution or raw opcode comparison this turn.

## Reproduction

`python tools/costumes_archive_audit.py /path/to/COSTUMES.BIG --caw-psx /path/to/CAW_PSX.BIG`

Optional reference archive can be omitted for independent reconstruction. Run without -O. All tests passed on supplied originals. The audit uses the shared RefPack encoder and validated PUP parser; no stored-byte fallback on encoding mismatch. Save Editor inventory regression: `python tools/costumes_inventory_regression.py --archive /path/to/COSTUMES.BIG`.

Next disc file: DATA.BIG (LBA 138670). Native rendering and all field semantics remain separate work.
