# FLUFF.OVR raw overlay audit (PS1)

Read-only identity, address and table validation:

```sh
python tools/fluff_overlay_audit.py /path/to/FLUFF.OVR
# Optional: point at the existing Save Editor resources directory to compare its CSVs.
python tools/fluff_overlay_audit.py /path/to/FLUFF.OVR --editor-resources /path/to/Save-Editor/resources
```

## File identity and layout

- 400,552 bytes, divisible by four (100,138 little-endian words).
- Original SHA-256: `cd6406052aab017f1d5ee3b3b980809d8c2a56f71f5e39b095cd22a4c2d434fd`.
- Matches the hash documented in Save Editor research/RESEARCH.md Stage 108.
- Existing documented load base 0x800B1B20, file-backed address range ending at 0x801137C8 exclusive; 12,751 trailing zero bytes. Exact meaning of trailing zeros is unverified.
- Raw mixed MIPS executable and data overlay; no standalone PS-X EXE header, BIGF or SHPP magic, nor identified RefPack stream. The file begins with a little-endian word and string data, not an archive directory.

## Revalidated existing research

The current Save Editor resources were obtained from its repository and compared with the uploaded file. All 39 group-heading pointers and all 1,016 menu-choice pointers resolve to the existing CSV text; group row counts agree for all 39 groups. All 19 two-byte table pairs at file offset 0x5CFE4 match WCW_costume_unlock_table.csv in order, followed by FF FF. This confirms the existing mappings, not their actual game effects.

Forty bytes at 0x5E328 are distinct values from 0..40 except 37, not a simple permutation of 0..39. Preserve the original values; semantic meaning of the unusual value is not established.

Existing address evidence from the research notes was checked against the uploaded source: the instruction at 0x800C6ACC is a JAL targeting 0x800DF38C, followed by a conditional branch at 0x800C6AD8. Previously documented byte-load instruction locations 0x800ECEAC, 0x800ECEB4, 0x800ECEE4 and 0x800ECEF4 are consistent with native LBU instructions. These are selected static checks, not full program verification.

## Limits and tracker

RAW_OVERLAY_LAYOUT_VERIFIED records source identity, mapped structure and the revalidation of existing research. It does not claim an independent instruction-by-instruction reconstruction, a complete code/data boundary map, a functional recompiler, or execution equivalence. Accordingly the reconstructed SHA-256 column is deliberately left blank. Nothing was extracted for distribution, no game code or assets were uploaded, and no runtime/app behavior was changed.

Next disc file: FONTS.BIG.
