# Native body and hair selector mapping

The verified native cheat trace is maintained in the [RECOMP research document](https://github.com/khant735/WCW-Backstage-Assault-RECOMP/blob/main/docs/research/NATIVE_BODY_CHEATS.md). The Save Editor now resolves the native appearance IDs through native-cpp/native_appearance_ids.hpp (read-only; no changes to the original preset). The roster texture preview shows the original menu-size index and converted model and hair IDs. Large Women changes internal body IDs 6 and 7 to 4 (SUPER HEAVY) and forces native hair ID 6 (LONG). Tiny Mode is separate and yields a 0.5x Q16 multiplier at model initialization. The helper accepts the original native cheat word; no new UI cheat toggle is introduced, and mesh deformation, full skin/atlas reconstruction and animation are not implied. A CTest target verifies the mapping and state transitions independently of the Windows GUI.

## Asset regression

Run `native_appearance_ids_test <path-to-CAW_DATA.BIG>` with the original USA archive. The optional test walks the actual nested CAW archives and checks all 64 x 4 costume presets, the 44 eligible body selectors (36 normal and 8 large female), and byte-for-byte immutability of the raw preset. Tested locally: 256/256 passed. The ordinary CTest target does not require game assets.
