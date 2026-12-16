# Roster costume names and icon dialog layout

Both Roster Previewer costume selectors and the CAW preset costume selector
now show all 256 researched USA costume names before a disc is opened.
They use the existing resources/unlocks/costumes.csv as an embedded,
generated table, keyed by archive row and zero-based costume slot. When
the mounted disc's FLUFF.OVR name table and wrestler.pch permutation can
be decoded and agree with the supported roster order, its names take
precedence. Otherwise the built-in USA names remain visible. No game disc
is needed to display labels, although a disc is still required to load
models, textures and CAT animations.

The selectors retain slot order and never sort/deduplicate, even if multiple
outfits have the same name. Changing either wrestler keeps that selector's
slot index (0-3) while updating its names. Model/animation/export selection
continues to pass archive row + zero-based slot, not an internal ID or string.

To update the embedded data after research changes:
`python tools/generate_native_costume_labels.py`
The optional CTest CSV check verifies that the generated header matches the
checked-in source. C++ compile-time checks also compare the internal ID
permutation against roster_core.hpp.

The Save Icon Filtering dialog now places its resolution and read-only
explanation in independent full-width rows below the preview and radio group,
with a third row for Apply/Cancel. Logical sizing shrinks only when the
work area cannot fit the normal dialog. No filtering or persistence changes
were made. A geometry regression test checks the separate rectangles at
100-300% scale and compact work-area sizes. Actual visual rendering on
Windows still requires inspection.
