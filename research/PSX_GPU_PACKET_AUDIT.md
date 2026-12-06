# PS1 GPU packet diagnostics

Run `python tools/psx_gpu_packet_audit.py path/to/main-ram.bin`.
Input is a little-endian main RAM snapshot, not VRAM or a save state container.
The tool reports structurally plausible single-polygon DMA records and direct
links between distinct recognized records. It does not establish that the
GPU actually submitted a particular chain.

TPAGE origin in 16-bit VRAM words is (64*(page&15), 256*((page>>4)&1)).
CLUT origin is (16*(clut&63), (clut>>6)&511).
The normalized page key excludes blending and non-addressing flags.
For 8-bit indexed textures, one VRAM word contains two texels.
A page starting 64 words later therefore starts 128 texels later.
A 256-texel page can overlap its neighbor. Do not assume independent
256x256 pages or a single palette for an entire atlas.

This diagnostic is independent of the editor UI, source-asset formats and
model assembly. It does not recover asset contents or establish source-file
bindings. Synthetic unit tests exercise packet linking and address decoding.
