# Universal Game Assets browser and extraction requirements
User requirement: browse into every file's contents and provide a one-time extraction of all files from the original BIN/CUE, including nested resources.

## Shared engine
Use the recovered root ea_universal_decoder.zip baseline (Git blob 5254492d9344c750cd880376dca3b25127b08d13). Browser and bulk exporter must share detection, decompression and container parsing. Preserve original bytes; unknown or unsupported files remain inspectable/exportable. Do not equate synthetic codec tests with real asset support.

## Browser
Expandable lazy tree, double-click to open, back/up navigation, breadcrumbs, search, hex inspection, raw and decoded export, appropriate previews. Show method, offset, sizes, parent chain, occurrence index, errors. Distinguish compressed wrapper, decoded payload and container children. Preserve duplicate names and avoid path traversal.

## Extract all
Single operation from BIN/CUE or mounted archives, recursively process all roots, preserve stored and decoded payloads and validated children, collision-safe paths, CSV/JSON manifest with SHA256, progress/cancel, explicit unresolved and skipped counts. No silent depth/row truncation. Bounded resource use with explicit limit reporting. Never overwrite source disc or existing output files. Handle XA/STR sector data separately from ISO9660 2048-byte data extents; verify actual sector layout.

## Current source blockers (src/WCWSaveEditor.py inspected 2026-12-04)
291–315 RefPack only 10 FB; 345–351 Form 2 rejected; 375–394 BIGF/BIG4 only; 1054 depth 8 and 50000 rows silent cap; 1071–1073 five archive roots only; 1113–1124 manual single-level browse; 2912–2918 depth 4 and raw BIGF/BIG4 only; 2940 escaped literal signature bug. Line numbers refer to inspected version and may drift.

## Acceptance
Browser and export enumerate identical occurrence IDs; nested compressed containers decode before parsing; duplicate names survive; unknown leaves export and inspect; malformed resources report errors without stopping unrelated roots; compare against historical 7104 entries and 5955 RefPack decodes, reconcile scope rather than hardcode counts. Full-disc validation required before claiming completeness. This document is requirements, not implementation.
