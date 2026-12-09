# Native V3O validation

A local C++17 G++ harness using the decoder logic from af4bc4e read the uploaded MOD3D.BIG BIGF directory and called decodeV3O on each .v3o member. Result: 110 passed, 0 failed, 17,957 vertices, 32,663 polygons. Independent binary audit: 29,939 triangles and 2,724 quads. Texture page counts: B8 7237, B9 5467, BA 7237, BB 5467, BC 4831, BD 2424. All logical vertex padding and packet opcodes checked matched expectations.

This is structural decoding validation, not visual or skeletal correctness validation. The harness was compiled locally, not through Windows CI. No original game assets are included.
