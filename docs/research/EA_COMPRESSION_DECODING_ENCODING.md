# EA compression research — recovered verification ledger
Recovered 2026-12-04 from prior project conversations. Historical reported tests, not independently rerun during this recovery. Do not confuse format documentation, synthetic verification, and real-game asset verification.

## Decoder entry points
- 0x80065AE0: reported decoder dispatcher.
- 0x80065FA0: reconstructed Huffman routine.
- 0x800130A0: reported decoder jump table.
- 0x80013070: reported resource type dispatch.
- 0x80071F78: reported resource loading chain.
- 0x800E90F4: reported costume archive selection.
Addresses require source cross-reference before changing code.

## Method registry
EA format references: https://problemkaputt.de/psxspx-cdrom-file-compression-ea-methods.htm and https://problemkaputt.de/psx-spx.htm
- 10 FB: RefPack/QFS LZ compression; 11 FB also reported in game dispatcher research.
- 90 FB: extended RefPack documented in EA reference research.
- 30 FB: Huffman.
- 32 FB: filtered Huffman.
- 34 FB: dual-filter Huffman.
- 46 FB: byte-pair.
- 4A FB: RLE.
- 4A 31: 16-bit RLE.
Registry is not proof that every method is used by this game.

## Huffman regression vectors
Prior conversation 2026-12-04 21:35–21:37 reported Python decoder and reconstructed MIPS routine 0x80065FA0 matching byte-for-byte:
| Input hex | Output hex |
|---|---|
| 30 FB 00 00 04 FF C1 14 18 21 90 | 41 41 41 41 |
| 32 FB 00 00 04 FF C1 14 18 21 90 | 41 82 C3 04 |
| 34 FB 00 00 04 FF C1 14 18 21 90 | 41 C3 86 8A |
Four zero padding bytes were reported necessary for decoder lookahead in the MIPS test harness; not established as part of on-disc stream format.
Variable-length integer: start width=2; consume zero bits increasing width until a one; return ReadBits(width)+(1<<width)-4.
Escape: positive count repeats previous byte; zero followed by bit 0 reads raw 8-bit literal; zero followed by bit 1 terminates.
Complex trees/control commands and real Huffman assets remain unverified in recovered evidence.

## RefPack and recursive inventory
Earlier recovered checkpoint reports 7104 archive entries, 261 nested BIG, 5955/5955 RefPack decodes, 5879 PUP, 367 PSH, 64 CAW BIN, 12 PAL, PUP SHPP offset 0x310, 32 integration tests. Original CSVs and executable tests not recovered here; treat counts as historical reported results, not fresh verification.

## Encoding / recompression
No verified encoder source, opcode-level encoding implementation, or encoder roundtrip results were recovered in this pass. Do not claim encoding is solved. Preserve decoder-compatible headers, length fields, command boundaries, termination and lookahead semantics when implementing. Required validation: decode(encode(payload)) equals payload; native MIPS decoder agrees; test literal-only, overlapping copies, maximum distances/lengths, boundaries, truncation and malformed input; validate nested archive rebuilding, alignment and offsets separately. Byte-identical compressed output is not required for lossless roundtrip unless original layout demands it.

## FE_SEC.BIG historical negative results
585238 bytes; reported entropy 7.999675/8; no BIGF/BIG4/SHPP/SHPS signatures; scattered 10 FB (11) and 90 FB (12) may be coincidental. zlib/raw DEFLATE/GZIP/XOR/repetition tests reported unsuccessful. Encryption or compression hypotheses remain unconfirmed. Do not rerun blindly or classify from entropy alone.

## Missing original evidence
ea_universal_decoder.zip, ea_universal.py, audit_payloads.py, WCW_payload_audit.csv, WCW_recursive_archive_inventory.csv and original encoder/test artifacts. Recover original files when accessible; retain hashes and provenance. Update this ledger after each verified finding, before starting another research phase. Keep both repositories synchronized. Never promote a hypothesis to verified without evidence.
