# LICENSEA.DAT sector-template audit (PS1)

Read-only structural check:

```sh
python tools/licensea_layout_audit.py /path/to/LICENSEA.DAT
```

- Physical size 28,032 bytes, exactly twelve 2,336-byte records.
- Original SHA-256: `492b094e1f8764a08a939c9a5f52bb14477eab7d24c17240bbb8eebfe772725c`.
- Each record has an eight-byte duplicated subheader (file/channel zero, submode 0x08, coding info zero), a 2,048-byte user area, and a zero-filled 280-byte area corresponding to EDC/ECC storage. No outer sync/address header is present in these records.
- First four user areas are zero-filled. Record 4 has 70 printable bytes containing a North American licensing notice and 1,978 zero bytes. Records 5–11 contain the platform boot-logo payload, with a 0x41 TMD-like header and one object, followed by 1,416 FF padding bytes after the documented 0x3278-byte extent.
- This is consistent with a sector/mastering template, not a standard BIG archive, image archive, or ready-to-use raw 2352-byte disc sector image. EDC/ECC fields are not validated as disc checksums and no disc sectors were generated.
- Existing Save Editor resource_children returns no recognized archive children.

## References and limitations

The format reference is PSX-SPX, [CDROM Format](https://psx-spx.consoledev.net/dev/ps1/cdr/cdromformat/) and its system-area description in the [PlayStation Specifications PDF, page 203](https://psx-spx.consoledev.net/psx-spx.pdf#page=203). The supplied file's record sizes, notice placement, zero areas, logo extent and padding match that description.

RAW_LICENSE_LAYOUT_VERIFIED means source identity and record layout only. The proprietary boot logo is not decoded, rendered, reconstructed or distributed; no licensing/authentication behavior or native runtime use is claimed. The reconstructed hash remains blank. No game assets or runtime code uploaded.

Next disc file: LOADSCRN.BIG.
