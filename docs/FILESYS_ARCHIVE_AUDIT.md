# FILESYS.BIG empty-container audit (PS1)

The uploaded file is exactly 16 bytes: a valid, empty BIGF container.

| Offset | Type | Value |
|---|---|---|
| 0 | 4-byte signature | BIGF |
| 4 | big-endian u32 logical size | 16 |
| 8 | big-endian u32 member count | 0 |
| 12 | big-endian u32 directory end | 16 |

There are no nested files, compressed data, alignment bytes or trailing data. The existing directory parser and BIGF serializer in tools/data_archive_audit.py regenerate the entire header independently from an empty entry list. The shared read-only FE verifier also passes:

```sh
python tools/fe_psh_archive_audit.py /path/to/FILESYS.BIG
```

Original and reconstructed SHA-256: `bbe18a1ef30cd08030b686a066750a1638c9d4cee94c61cb761dcff1fdbb089e`.

The existing Save Editor resource_children and big_entries functions return an empty list, not an error. No additional decoder or application code change is necessary. Native runtime use of this empty container is not established, and its emptiness alone is not a reason to remove it from the disc file set.

Status: EXACT_EMPTY_BIGF. Next disc member: FLUFF.OVR.
