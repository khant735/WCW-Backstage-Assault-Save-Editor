# LOADSCRN.BIG round-trip audit (PS1)

Read-only structural verification:

```sh
python tools/fe_psh_archive_audit.py /path/to/LOADSCRN.BIG
```

## Results

- Physical size 6,391,552 bytes; BIGF logical size 6,391,549; directory end 509; first member 512. Three zero padding bytes, then all 26 members contiguous.
- Original and reconstructed SHA-256: `74a6bdcc0d949450761e92e8ba4e64edaac1467b7737116fd2459956b1786387`.
- 26 SHPP members, one 0x42 direct-color image per member. All images 512x240, yielding 122,880 little-endian u16 samples and 245,760 payload bytes apiece; all sample high bits clear. Total 3,194,880 samples, 6,389,760 payload bytes. All 26 planes distinct. No palettes, RefPack or additional compressed streams.
- Filename group counts: eight standard, nine W_ prefixed (case-insensitive), seven L_ prefixed, two legal/title. Filename categories alone do not establish actual native display conditions.
- All SHPP containers use optional eight-byte directory metadata. Internal four-byte IDs are not globally unique; preserve outer filename and occurrence.

## New direct-color extent variant

24 mode-0x42 image headers have zero high-24-bit length, and their blocks end exactly after the direct-color plane. The legal.psh and title.psh image headers instead have packed word 0x03C01042, whose high 24 bits are 245,776 bytes (16-byte image header plus the 245,760-byte plane). Each is followed by one 16-byte name record (u32 type 0x70 and 12-byte NUL-padded name). No additional palettes.

The existing shared SHPP verifier has been extended to validate both zero and explicit image extent variants and bounded name metadata. Every u16 sample is checked and repacked; no image files generated. Regression tests include FE_ONCE direct-color examples and HUD/FE_MAIN/FE_PINUP plus DATA icons.

## Prior research cross-check

The earlier 26 November loading-screen investigation reported 72 recognized VRAM uploads with 100% hash-match rate, 12 presentation events, and two framebuffer identities; those historical results are not a fresh runtime trace. The ten reported filename identities (legal, title, load, post, semi, media, bath, locker, block, parkade) are present in this archive. All have the previously reported 512x240 dimensions, and this round-trip adds complete on-disc coverage of all 26 entries. Native colour conversion/blending, display timing and actual presentation of every entry are not established by this test.

Existing Save Editor resource_children and big_entries enumerate all 26 outer members and one child per member. No application code or original assets uploaded.

Status EXACT_PSH_RAW. Next file: MOD3D.BIG.
