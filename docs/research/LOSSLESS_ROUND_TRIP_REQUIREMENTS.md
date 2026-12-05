# Lossless round-trip acceptance requirements

Every supported archive, compression and encryption layer must have an inverse reconstruction path. Distinguish:
- Stored replay: original bytes retained, not proof of encoder correctness.
- Semantic round trip: decode(encode(decoded)) equals decoded.
- Exact reconstruction: independently reconstructed stored bytes equal original bytes, including headers, command choices, padding and trailing bytes.
- Edited rebuild: modified contents encode and decode correctly; original stored bytes need not match.

Preserve ordered directory occurrences, duplicate/empty names, raw name bytes, offsets, gaps, alignment, reserved fields, compression command provenance and encryption metadata. Unknown data must remain intact. Never infer encryption merely from high entropy.

Test each nested layer and complete archive using byte equality, SHA-256, lengths and first differing offset. Report exact, semantic-only, replay-only, unsupported or failed separately. Do not claim native encoder equivalence from synthetic decoder vectors. Validate edited rebuilds against the native game loader before marking production-ready. Preserve original files and never overwrite them during tests.

Current status: encoder equivalence and full-disc reconstruction are not established. Existing candidate decoders require application-level tests and retail asset validation.
