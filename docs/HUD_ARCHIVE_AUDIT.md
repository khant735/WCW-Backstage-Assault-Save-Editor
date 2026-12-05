# HUD.BIG round-trip audit (PS1)

Run the shared read-only SHPP verifier against the locally held original:

```sh
python tools/fe_psh_archive_audit.py /path/to/HUD.BIG
```

## Results

- 52,556 physical bytes; BIGF logical size 52,554, directory end 258, first member at 260. Two zero padding bytes; remaining members contiguous.
- Original and reconstructed SHA-256: `670eb1651fafde6f146491b9b9274526345a8716ff3ad861cf5f2ec2e5320c78`.
- 14 SHPP containers, 33 raw image records: 26 mode 0x40 (4-bit indexed), seven mode 0x41 (8-bit indexed). No RefPack data.
- 83,891 visible pixel indices and 46,320 raw plane bytes, including 82 full row-padding bytes and 164 terminal plane alignment bytes. All palette words, image header fields, offsets and bounded padding retained.
- 12 SHPP containers omit the optional directory metadata and two retain it.
- center.psh contains ten image entries and overlay.psh eleven; filenames and IDs alone do not prove the meaning of each on-screen HUD element.

## Alignment correction

The previous FE_ONCE audit established that some raw 8-bit images require eight-byte terminal alignment. HUD.BIG confirms the same exception also applies to raw four-bit images. Six blocks have lengths matching only eight-byte alignment: cpu.psh, name1.psh, name2.psh, p1.psh, p2.psh (8-bit), and demo.psh (4-bit). The latter is 175x47, packed row bytes 88, payload bytes 4,136 (not 4,144).

The shared verifier now accepts verified raw 4-bit and 8-bit lengths of align(stride*height, 8) or align(stride*height, 16). It retains the exact observed length and padding, and still requires the established 16-byte alignment for compressed blocks. Row stride remains aligned to two bytes. The original FE_MAIN, FE_ONCE, FE_PINUP and DATA icon tests are regression checks.

## Cross-check and limitations

Existing Save Editor resource_children/big_entries returned all 14 outer entries and 33 SHPP children. The updated verifier is an audit tool, not a UI or runtime patch. Native HUD display logic, blending and field semantics remain unverified. No image assets rendered or uploaded.

Status EXACT_PSH_RAW. Next disc file: LICENSEA.DAT.
