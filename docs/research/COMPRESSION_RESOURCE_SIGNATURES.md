# Compression and resource signature registry
Supplement to EA_COMPRESSION_DECODING_ENCODING.md. Identification reference, not proof of game usage. ASCII signatures are shown in on-disk byte order.
| Hex | Name | Category |
|---|---|---|
| 46 FB | BPE / byte pair encoding | EA compression |
| 10 FB | RefPack/QFS | EA compression |
| 11 FB | RefPack variant | EA compression |
| 90 FB | Extended RefPack | EA compression |
| 30 FB | Huffman | EA compression |
| 32 FB | Filtered Huffman | EA compression |
| 34 FB | Dual-filter Huffman | EA compression |
| 4A FB | RLE | EA compression |
| 4A 31 | 16-bit RLE | EA compression |
| 44 58 54 31 | DXT1 / BC1 | Texture FourCC |
| 44 58 54 32 | DXT2 | Premultiplied-alpha BC2 |
| 44 58 54 33 | DXT3 / BC2 | Texture FourCC |
| 44 58 54 34 | DXT4 | Premultiplied-alpha BC3 |
| 44 58 54 35 | DXT5 / BC3 | Texture FourCC |
| 44 44 53 20 | DDS | Texture container |
| 53 48 50 50 | SHPP | EA graphics container |
| 53 48 50 53 | SHPS | EA graphics container |
| 53 48 50 49 | SHPI | EA graphics container |
| 42 49 47 46 | BIGF | EA archive |
| 42 49 47 34 | BIG4 | EA archive |
| 10 00 00 00 | TIM | PS1 texture candidate |
| 50 53 2D 58 20 45 58 45 | PS-X EXE | PS1 executable |
| 89 50 4E 47 0D 0A 1A 0A | PNG | Image container |
| 50 4B 03 04 | ZIP local header | Archive |
| 1F 8B | GZIP | Compression container |
| 78 01 / 78 5E / 78 9C / 78 DA | Common zlib headers | Compression candidates |
| 42 5A 68 | bzip2 | Compression container |
| FD 37 7A 58 5A 00 | XZ | Compression container |
| 37 7A BC AF 27 1C | 7z | Archive |
| 04 22 4D 18 | LZ4 frame | Compression container |
| 28 B5 2F FD | Zstandard frame | Compression container |

## BPE
Dictionary-based byte-pair expansion. Preserve the exact EA variant's dictionary serialization, block boundaries, expansion order, termination and length semantics from native code before implementing an encoder. No original BPE regression vectors or encoder source recovered in this pass. Do not substitute a generic BPE implementation and mark verified.

## DXT / BC
BC1 uses 8 bytes per 4x4 block; BC2/BC3 use 16 bytes per block. BC1 uses RGB565 endpoints and 2-bit selectors; BC2 adds explicit 4-bit alpha; BC3 uses alpha endpoints and 3-bit selectors. DXT2/4 use premultiplied alpha. Raw blocks have no required magic. These are reference formats, not verified native WCW PS1 formats. PS1 TIM commonly uses 4/8-bit indexed or 16/24-bit direct color; validate CLUT and image block sizes.

## Classification rules
Validate header, bounds, decoded length, structural consistency, native loader references and roundtrip tests. Never infer format solely from two-byte signatures or file extensions. PUP, PSH, V3O, PAL, BIN and BIG names do not establish magic or compression. Record nested resource offsets and distinguish compression wrappers from payloads. STR/MDEC video and XA/SPU ADPCM audio are separate codec families; no universal ASCII magic is assumed. Raw DEFLATE and raw texture blocks may lack magic. Preserve unknowns rather than invent signatures.
Reference: https://problemkaputt.de/psxspx-cdrom-file-compression-ea-methods.htm
