# FE_SEC.BIG deterministic filler audit (PS1)

Read-only verification of the locally held original file:

```sh
python tools/fe_sec_audit.py /path/to/FE_SEC.BIG
```

## Finding

Despite the name, the supplied 585,238-byte file is not a standard EA BIG archive. It contains no BIGF, BIG4, SHPP or GIMX signatures, and no EA container directory was found. This explains the earlier reports that standard EA BIG tools could not open it. The isolated two-byte compression-like signatures occur within verified deterministic filler, not actual compressed resources.

The entire file is accounted for by a continuous deterministic byte sequence with two inserted metadata fields, not encrypted image payloads.

| Physical offset | Length | Classification |
| --- | ---: | --- |
| 0 | 11,223 | Deterministic filler |
| 11,223 (0x2BD7) | 4 | Little-endian u32 value 11,730 |
| 11,227 (0x2BDB) | 326,451 | Deterministic filler |
| 337,678 (0x5270E) | 44 | Printable ASCII build identifier followed by NUL |
| 337,722 (0x5273A) | 247,516 | Deterministic filler |

The build marker references beta version 1.0 (0.4), SubmissionCD and CQC. The semantic meaning of the integer and the runtime purpose of this file remain unverified.

## Verification method

The repeated 64 KiB offsets showed additive byte differences following successive powers of -3 modulo 256. A linear congruential recurrence matched the initial sequence; the low 24 state bits were inferred uniquely by testing all 65,536 possible lower bits against the observed prefix. The observed low-24-bit seed is 0xE3; higher state bits cannot be inferred from the output byte alone. The same continuously advanced sequence accounts for all 585,190 filler bytes, without advancing the state during the two inserted metadata records. The verifier checks each byte independently and hashes the regenerated sequence and typed metadata in order without exporting a file.

Original and independently reconstructed SHA-256:
`9c5c708ae1b316b318324d098e2da4c4f6cd1f6f13048e957f683bea1cbce820`.

Total: 585,190 filler bytes and 48 metadata bytes; no unexplained residue.

## Cross-checks and limitations

The existing Save Editor's BIG parser rejects the file and resource_children returns no children, consistent with the format evidence. Do not route this file through a normal BIG or RefPack decoder solely because of its filename. No application or runtime behavior was changed. This analysis verifies the on-disc structure only; no native consumer, security-check behavior, or runtime requirement is established. No game content is exported or uploaded.

Status: EXACT_DETERMINISTIC_FILLER. Next disc file: FILESYS.BIG.
