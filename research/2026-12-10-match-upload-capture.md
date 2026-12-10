# Match capture comparison

Read four Jarrett CAW RAM captures and In-game-ram.bin. Both 48-byte tables at RAM offsets 0x10ff00 and 0x10fe70 are identical across CAW captures but entirely zero in match RAM. big-sexy-ram.bin and big-sexy-vram.bin are not mounted in this session.

Compared 128-byte VRAM rows at word X=512,576,640,704,768,832,896,960 and Y=256..511 against match RAM, excluding rows with fewer than nine distinct bytes. Counts of matching rows respectively 4,4,3,2,34,0,0,0. At X768 Y321..325 unique matches at RAM offsets 0x19a540,0x19a5c0,0x19a640,0x19a6c0,0x19a740; Y328..334 also unique, same 128-byte stride. Candidate contiguous indexed image buffer, not yet identified as a specific body part. Other matches at X512..704 Y256..259 are nonunique and may be palette data. No claim of complete atlas reconstruction. No build changes.
