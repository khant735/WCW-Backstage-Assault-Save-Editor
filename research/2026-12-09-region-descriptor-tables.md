# Region descriptor tables
Verified directly in four mounted Jarrett CAW RAM captures and FLUFF.OVR disassembly. At 0x800EBAB8 region pointer table 0x8010FAC0 is formed, at 0x800EBB14 region object loaded, +0 count at 0x800EBB24, +4 descriptor pointer at 0x800EBB58, stride 25 via instructions 0x800EBB48..54. Descriptor pointer passed on stack at 0x800EBC30 to 0x800EB844 at 0x800EBC3C (second call 0x800EBDFC). +3 masked with 0x7f for dispatch, bit 7 separately tested at 0x800EBC4C. Working record stride 24 at 0x800EBD44.
All 128 descriptors have identical bytes +1,+2,+3 across all four captures. Below are ordered (start,count,flags) triples in decimal; zero-count entries retained. Region numbers are original selector indices, not inferred anatomical names.
0,1 (15 each): (1,32,0),(1,32,0),(240,12,0),(33,2,0),(230,10,0),(65,5,0),(202,10,0),(110,25,0),(160,25,6),(1,1,7),(210,20,0),(252,4,0),(70,15,0),(41,10,0),(210,20,0)
2: (210,20,0)
3: (1,32,0),(1,32,0),(33,8,0),(0,0,0),(0,0,0),(113,32,0),(59,16,1),(1,1,2),(202,10,0),(192,10,0),(145,32,0)
4: (1,32,0),(1,32,0),(41,8,0),(113,32,0),(75,16,129),(1,1,2),(202,10,0),(192,10,0),(145,32,0),(0,0,0)
5,7: (1,32,0),(49,5,0),(91,22,0),(113,32,0),(0,0,5),(0,0,3),(212,22,0),(177,15,0),(91,22,0),(145,32,0)
6,8: same as 5 except second start 54.
9: (1,32,0),(35,3,0),(38,3,128),(160,25,0),(185,25,1),(0,0,1),(1,1,2),(1,1,2),(0,0,4),(85,25,0),(51,7,0),(58,7,128),(135,15,0),(135,25,0),(135,25,0)
10: same as 9 except slots 5,6,7 (zero based) are (150,10,1),(0,0,1),(0,0,1).
11: (1,32,0),(85,25,0),(160,25,0),(0,0,4),(51,7,0),(58,7,0).
Region 11 descriptor 1 starts at 85 and reserves 25 entries, not 24; previously observed boot pixels use 85..108, reserved end 109. Region 11 descriptor pointer 0x8010F854, descriptor 1 begins 0x8010F86D; first four bytes 0d 55 19 00 in all captures. Fixed ranges are observed for these captures only; origin of tables on disc and remapping algorithm still unknown. No native integration yet.