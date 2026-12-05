# CAW_DATA.BIG audit
Original size 128182; SHA256 f3f3aa6bacedf7b11889838d0743bad7fd2aef3e6ad29e7395928e46c86a702f.
Root BIGF declared size 128165; trailing difference 17 bytes.
Actual Python tests on uploaded original: 6/6 BIGF directory rebuilds byte-equal with preserved gaps and unchanged leaves; 96 leaves, 92 RefPack 10FB streams decoded to 176896 bytes; 15847 commands regenerated from decoded literals and original command choices, 92/92 byte-equal, zero trailing compressed bytes. Four raw leaves: wrestler.bin 70260, cawhead.bin 20, cawgroup.bin 120, cawcolor.bin 7144.
Status PROVENANCE_MATCH: independent encoder command selection, internal leaf reconstruction and combined end-to-end rebuild not yet verified. No encryption established.

## Combined recursive test
Actual uploaded binary tested: all six archives rebuilt recursively, all 92 RefPack streams regenerated using 15847 original command choices, four raw leaves retained. Entire output equals input (128182 bytes), SHA256 f3f3aa6bacedf7b11889838d0743bad7fd2aef3e6ad29e7395928e46c86a702f. Independent command selection and internal leaf reconstruction remain pending. Original gaps and trailing bytes preserved.
