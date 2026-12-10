# Gameplay buffer verification

Reopened In-game-ram.bin (2097152 bytes) and In-game-vram.bin (1048576 bytes). Compared VRAM rows y=256..511, word X=768, 128 bytes per row, against RAM offset 0x19a540+(y-321)*128. Exact equality occurs for every row 321..365 inclusive, and no other row in the scanned range. Total 5760 bytes, RAM offsets 0x19a540..0x19bbbf inclusive. Rows 320 and 366 do not match. This is a verified contiguous correspondence, not proof of full image dimensions, identity, palette or upload routine. No game bytes committed. No executable changes.
