# Roster Previewer native skin palette lookup

The roster native resource inspector, manual texture placement and saved
binding restore previously decoded raw PUP palettes without selecting the
original skin base. This change is scoped to the roster native-disc path;
the standalone viewer and general asset decoders remain unchanged.

Evidence from the Big Sexy RAM overlay and original CAW_DATA.BIG:

- Preset records are 246 bytes per costume. Byte 0 is the body selector
  (native 800E8AB4 uses the 8-entry table at 8010FB70: 0,0,0,0,0,0,1,1);
  byte 1 is the skin selector. The native routine at 800E87C4 selects
  skint_01.big or skint_02.big, and 800E8FB0 formats skint1%02X.pal.
- The selected palette is a 512-byte little-endian BGR555 payload. Native
  800EA194–800EA1AC invokes 800EB0FC to replace the skin-source PUP palette
  before remapping. Do not replace the entire palette of a clothing PUP.
- The eight original skin PUPs contain indices 0–31. The layer descriptors
  at 8010FAC0 have 25-byte entries, giving the family-to-skin-base
  associations in roster_skin.py. At 800EC1B4–800EC1C8, 03E0 and 83E0 are
  remapped to transparent index zero; near-black entries become 0421.
- Individual costume layers are previewed over the corresponding skin base
  only if the descriptor family and dimensions establish a unique match.
  Other images retain the raw palette. This does not reconstruct the full
  native layer order, masked recolour arithmetic, geometry associations or
  final GPU CLUT, and does not modify existing local exported OBJ/PNG files.

Validation on the original local CAW_DATA.BIG: all 64 original 984-byte
costume records exactly match the bundled preset database. All 256 costume
slots resolved an existing 512-byte palette and eight valid skin PUPs.
Booker T and Stevie Ray use SKINT106.pal, Norman Smiley SKINT103.pal,
and Jeff Jarrett and Kevin Nash SKINT101.pal, in all four slots.
The selected SKINT101 first 32 palette words were previously verified against
indices 1–32 of captured final CLUTs. No original archive or game assets
are added to this repository.

Automated tests cover original preset selectors, synthetic palette and
transparent-layer composition, preservation of opaque non-skin pixels,
unknown/ambiguous families, costume switching, body bank selection,
saved profile restoration and unchanged generic PUP decoding.
Full rendered Booker T / Norman Smiley comparison requires their original
costume archive and a matching native geometry/atlas binding.
