# Stage 139 — Defender animation exclusion

Reopened original FLUFF.OVR and Stage 135 motion_catalogue.csv and Stage 136 observed_slot_choices.csv. Filtering the 557 descriptors to Stage 137 category selectors (1,2,3,5,6,8,9,10,11,12,13,17,19,22) yields 406 unique IDs: 258 flag +19=0 and 148 flag +19=1. All 148 flagged descriptions end in " - D"; none of the 258 unflagged descriptions do. No flagged ID appears in observed preset assignments.

Original FLUFF instructions verified directly:
- 800BD190 92620019: load descriptor flag
- 800BD198 14400027: branch on nonzero to 800BD238
- 800BD23C 24030018: default classification 24
- 800BD244 A0430000: store default classification
- 800D2874 90430000: load runtime classification
- 800D2880 10620005: compare first menu filter
- 800D2890 1462000D: reject if second filter differs

Category selector counts (unflagged / flagged):
1 65/65; 2 10/0; 3 8/0; 5 8/2; 6 14/12; 8 22/22; 9 21/11; 10 25/15; 11 5/5; 12 6/0; 13 10/0; 17 13/13; 19 47/0; 22 4/3.

Conclusion: flagged defender animations excluded by runtime classification 24, which is not a Stage 137 category filter. Unflagged IDs are candidates, not exhaustive verified selectable choices: additional lookup rejection at 800BD1B0 remains to be resolved. No save editor changes. Next: trace lookup and controller slot assignment.
