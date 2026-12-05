# GAME.OVR raw overlay audit (PS1)

Read-only source identity and static mapping verification:

```sh
python tools/game_overlay_audit.py /path/to/GAME.OVR
```

## File identity

- 403,052 physical bytes, 100,763 little-endian words.
- SHA-256: `7b934b6e2f7b92691879c7f46e6a8b5ef1f3633ca871c28b35ace0820a243d25`.
- 125,975 trailing zero bytes. The purpose of this tail is not established.
- Raw mixed MIPS code/data overlay, without a standalone PS-X EXE header or identified BIGF/SHPP container. Three incidental 10 FB sequences at file offsets 0x14F3, 0x5678 and 0xE45F all fail the existing strict RefPack decoder (invalid backreferences).

## Static mapping evidence

The same base as previously documented for FLUFF.OVR, 0x800B1B20, is strongly supported by independent address scoring. In a bounded code-likely prefix of 0x38000 bytes (not a proven code-section boundary), 449 negative stack-allocation prologue signatures and 549 distinct candidate MIPS JAL target addresses were identified. Matching target-address minus file-offset pairs against candidate bases in 0x800A0000..0x800BFFFF yields 359 matches at 0x800B1B20. Runner-up 0x800B1B18 matches 33. This is heuristic static evidence, not a native loader execution trace.

At the candidate base, the file-backed range ends at 0x8011418C exclusive. The leading word is 6, followed by five aligned in-range addresses and a zero word. Seven further aligned in-range addresses follow; their semantic purpose is not assigned. Both overlay files overlap in address range, compatible with overlay swapping, not proof of its runtime sequence.

## Cross-check and limitations

Previous project conversations focused on directional input and analog handling in GAME.OVR and SLUS_012.74; exact control semantics were not established by that research. Existing RECOMP documentation describes generated game/overlay sources, but this stage does not certify those sources or runtime compatibility. The existing Save Editor container parser returns no internal archive children, consistent with this being a raw executable overlay.

RAW_OVERLAY_LAYOUT_VERIFIED is source identity and bounded structural validation only. No full code/data boundary map, independent instruction reconstruction, recompile or execution equivalence claim; reconstructed hash deliberately left blank. No game code or assets uploaded, no app/runtime changes.

Next disc file: HUD.BIG.
