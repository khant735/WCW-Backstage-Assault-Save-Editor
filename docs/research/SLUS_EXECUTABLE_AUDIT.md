# SLUS_012.74 — disc file 19 (PS1)

Status: **RAW_EXE_LAYOUT_VERIFIED**.

Reproduce the read-only checks with Python 3, using your own USA disc file:

```sh
python tools/slus_executable_audit.py /path/to/SLUS_012.74
```

## File identity

| Field | Value |
|---|---|
| Physical length | 1,069,056 bytes |
| PS-X EXE header | 2,048 bytes |
| Loaded image | 1,067,008 bytes (0x104800) |
| Entry PC | 0x80013688 |
| Load address | 0x80010000 |
| Exclusive image end | 0x80114800 |
| Initial stack base | 0x801FFFF0 |
| SHA-256 | 95c493bbe03038b6d876ee510c6977dd67041a196d8b50211380749dfff9ca37 |
| SHA-1 | 9f2d69ce81105b8bc16913c70978567bcab6d130 |
| CRC32 | 7807e51c |

Header size, declared image extent, alignment, reserved and optional zero fields, entry/stack bounds, and region marker/padding all pass.

## Overlay and repository cross-checks

- The entry PC, load address, image size and stack base independently match the current RECOMP `game.toml` values.
- The loaded image has a trailing 535,108-byte zero suffix beginning at 0x80091DBC. Both previously audited file-backed overlay extents at 0x800B1B20 fit fully inside it: FLUFF.OVR ends at 0x801137C8, GAME.OVR at 0x8011418C (exclusive). This demonstrates compatible static ranges, not how or when the native loader swaps overlays.
- Save Editor `research/RESEARCH.md` documents save CRC-16 with polynomial 0xA001, seed 0xFBEA and no final XOR. The uploaded EXE contains both complete 256-byte tables at 0x80090EC0 and 0x80090FC0; all 512 values match independent generation from the standard reflected polynomial. The two documented seed-immediate locations 0x800708A8 and 0x800708B4 contain the expected 0xFB and 0xEA values respectively. The previously audited local Editor source uses the same polynomial and initial value. This corroborates the existing CRC research, not all runtime checksum paths or save acceptance.
- Negative tests: single-byte changes to signature, PC, declared size, CRC table, seed immediate and otherwise opaque payload, plus one-byte truncation, were each correctly rejected.

## Limits

The source hash and bounded static structure are verified. The reconstructed hash stays blank because this is not an independent code reconstruction, execution-equivalence test or complete code/data map. No executable, instruction output, game assets or runtime/application changes are included.

Next disc file: SYSTEM.CNF (20/24).
