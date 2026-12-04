# Research continuity checkpoint — 2026-12-04

Shared by WCW Backstage Assault RECOMP and Save Editor. Read this before resuming research. This is a recovered conversation checkpoint, not a fresh binary verification. Treat numerical results and function labels as previously reported until corroborated against source and artifacts. Do not overwrite stronger existing evidence.

## Archive audit
Reported inventory: 7,104 entries, 261 nested BIG archives, 5,955/5,955 RefPack resources decoded, 5,879 PUP, 367 standalone PSH, 64 CAW BIN, 12 PAL; PUP SHPP offset 0x310; 32 integration tests passed. Investigated RefPack, Huffman (30/32/34 FB), BPE, RLE, DXT1; coverage of non-RefPack formats not established here.
Reference: https://problemkaputt.de/psxspx-cdrom-file-compression-ea-methods.htm
Original disc BASLUS-01274; prior chats received full BIN and COSTUMES.BIG, CAW_DATA.BIG, CAW_PSX.BIG, DATA.BIG, MOD3D.BIG. Filelist.txt also supplied. Do not assume these attachments are accessible in a new session.
FE_SEC.BIG remains incompletely understood; EA BIG Editor, FinalBIG, BIGGUI and XCC Mixer previously failed to recognize it. Front-end TV graphics incomplete.

## Decompiled code leads
| Address | Previously reported role |
|---|---|
| 0x800E90F4 | Costume archive selection |
| 0x80071F78 | Resource loading chain |
| 0x80065AE0 | Decoder dispatcher |
| 0x80065FA0 | Huffman decoder |
| 0x800130A0 | Decoder jump table |
| 0x80013070 | Resource type dispatch |
| 0x8006FFF8 | Probable allocator |
| 0x801124C0 | Resource cache global |
| 0x80112294 | Resource cache global |

Costume archive formula reported: (wrestler_id & 0xFF)*10 + (costume_slot & 0xFF). Jeff Jarrett slots 0–3: costu300.big through costu303.big. Fourth costume nWo Jarrett; unlock flag unresolved, previous attempts did not unlock it. Do not present guessed offsets as confirmed.

## Artifact recovery index
Previously reported filenames (existence/location not verified in this checkpoint): ea_universal_decoder.zip, ea_universal.py, audit_payloads.py, WCW_payload_audit.csv, WCW_recursive_archive_inventory.csv, WCW_costume_unlock_table.csv, costume_presets.bin, Filelist.txt, wcw-costume-trace.csv.

## Save editor and rendering
Editor uses extracted .sav, not full .mcd; do not assume offsets match the first 16 KiB of a memory card. Save identifier BASLUS-01274WCWBSA. Save stores values/tables rather than model assets. Goal: original roster and CAW static models, all four costumes, shared parts/palettes, multi-archive loading directly from BIN/CUE or extracted files. Missing hair, green tint, incorrect face overlay from shorts/kneepads and unresolved UV assignments were observed. Preserve original textures; bicubic preferred over Lanczos and prior AI upscaling. PS1 original has no mipmapping. Vulkan preferred; prior software rendering 5–7 fps; black-background Vulkan test ~60 fps but grid/axes absent. Viewer controls include compass, radar, zoom, rotation, pan/pivot, axes, grid, texture toggle, V-sync, filtering and render-panel-only fullscreen. Avoid regressing mouse wheel/drag and Shift-arrow controls, previously repaired. 

## Resume point (reported 22:40)
1. Inspect both repositories and existing research artifacts before repeating work.
2. Scan all 57 generated C shards for native V3O loader and callers.
3. Trace skeleton transformations, hierarchy/joints, normals and lighting.
4. Resolve raw decoder jump-table entries and remaining nested formats using native code.
5. Resolve body/hair/texture/palette assignments and render four original Jarrett costumes.
6. Keep costume unlock flag research separate from archive selection.

## Continuity protocol
After each research stage, commit evidence, exact addresses/offsets, source paths and revision, reproducible commands, test results, failed approaches and next unresolved step. Distinguish verified, reported, inferred and unknown. Never restart a completed audit solely because a new chat begins. Cross-check both repositories:
- https://github.com/khant735/WCW-Backstage-Assault-RECOMP
- https://github.com/khant735/WCW-Backstage-Assault-Save-Editor
