# Native unlock dialog audit — 16 December 2026

Compared all six supplied screenshots (Python 153115, 153143, 153153; C++ 152812,
152826, 152839) with the Python dialogs in src/WCWSaveEditor.py and the native
dashboard. The native dashboard was routing all three buttons into a filtered
shared prototype window, leaving a single dropdown, immediate writes, empty
space and the prototype's save-icon paint. The Python dialogs showed all
checkboxes, with bulk actions and staged Apply/Cancel; the arena dialog was
unlock-only. Its displayed roster row numbers were incorrectly used as game IDs.

## Mapping evidence

* The existing native roster_core.hpp permutation agrees with all 64 rows of
  resources/unlocks/roster.csv and the documented original wrestler.pch +0x1F6
  to runtime +0x1A mapping (FLUFF 800BEDF0). The native dialogs use that
  permutation rather than changing it. Show the internal ID first and the
  archive row in brackets. Six entries are custom templates, not six proven
  unlockable playable wrestlers.
* The 19 documented zero-based costume slots in resources/unlocks/costume_locks.csv
  use 12 internal-ID bits, as checked by FLUFF 800DEE14 and 8010EB04.
  The new named rows use the later research, not the Python screenshot's
  incorrect associations (e.g. internal ID 12 = Don Harris, not Custom A;
  ID 19 = Jeff Jarrett, not David Flair). No individual costume bit is invented.
* resources/unlocks/arenas.csv identifies seven permanent restriction bits at
  0x292, including Locker Rooms bit 4 and Loading Bay bit 5. Runtime GAME IDs
  for those arenas are reversed; do not use them as save-bit indices.
  The alternate 0x42B field and progress 0x3BA remain untouched.
* Static evidence establishes these candidate masks, not a complete proof of
  every reward or live-game availability. See resources/unlocks/README.md.

## Native behaviour

Dedicated modal dialogs, four columns of 16 wrestler checkboxes, 12 named
costume-group checkboxes, and seven arena checkboxes. Checked means the mapped
restriction is clear. All dialogs provide Unlock all, Restore original (only
these flags from the initially opened save), Apply and Cancel. Closing the
dialog also cancels. Arena checkboxes additionally permit setting the mapped
permanent restriction explicitly, including restoring its original state.
Changes stay in memory until the existing export path is used. The icon is
not part of these dialogs. Compact sizing uses the logical work area.

Only 0x280–0x287 (wrestlers), the 12 documented bits in 0x288–0x28F
(costumes), and low seven bits of 0x292 (arenas) are editable here.
Unknown bits, CRC coverage, progression, icons, score/CAW data and the
alternate arena byte remain unchanged. Existing export checksum repair is
unchanged.

## Verification

Local GNU C++20/C++17 direct compilation (CMake not installed) and execution
of the 12 existing registered native test targets plus the new
unlock_dialog_core test: 13 passed. The nonregistered direct_roster_pose_test
compiled but needs the original PS1 disc; it was not run against real assets.
CPU texture filter smoke test passed. All 64 roster mappings, 19 costume-slot
records, and seven arena masks were also compared to the research CSVs.
New tests include individual changes, bulk, restoration, no-op, cancellation
staging, full-save byte isolation and unchanged valid CRC values.

Windows build and live GUI verification require the Windows CI runner and/or
a Windows test session; real-save and game reload verification remain pending.
