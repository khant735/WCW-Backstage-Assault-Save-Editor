# Runtime descriptor differences
Read FLUFF.OVR and all four Jarrett CAW RAM files directly. Region pointers at RAM offset 0x10fac0, region object LE32 count and descriptor pointer, stride 25. Compare original overlay at descriptor RAM offset minus 0xb1b20.
Capture order (sorted filenames): Slapnuts, Yellow Shirt, Yellow Trunks, nwo-Jarrett.
Region 3 tshir0 selection: 24,10,0,24; lgoch0: 8,0,0,12.
Region 4 tshir1, regions 5/6 tshir2, regions 7/8 tshir3, region 9 tshir4 and region 10 tshir5: 24,10,0,24.
Region 11 boots0: 13 in all; pants2: 17 in all; kneep2 twice: 3 in all. Region 0/1 heads0 and face_1: 21 in all; hair_1 and region 2 hair_0: 3 in all.
Comparing all 128 Slapnuts descriptors against original templates, number of changed bytes by offset 0..24: [54,0,0,0,0,0,0,0,0,0,0,0,16,16,15,0,4,4,4,0,1,1,1,0,0]. Thus offsets 1..11 unchanged, but runtime parameters at 12..14,16..18,20..22 also change. Do not assume selection alone reconstructs colour parameters. No native implementation or compilation in this step.
