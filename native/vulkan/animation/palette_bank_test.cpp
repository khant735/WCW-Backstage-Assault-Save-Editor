#include "wcw_palette_bank.hpp"
#include <iostream>
int main(){
 using namespace wcw;
 CostumePaletteBank a{},b{};
 a.paletteA.fill(7);a.paletteB.fill(8);
 b.paletteA.fill(11);b.paletteB.fill(12);
 for(auto& t:a.auxiliary)t.fill(9);
 b.auxiliary[0][31]=4;
 mergePaletteBank(a,b,30,2,true);
 if(a.paletteA[29]!=7||a.paletteA[30]!=11||a.paletteB[31]!=12||a.paletteB[32]!=8)return 1;
 if(a.auxiliary[0][30]!=9||a.auxiliary[0][31]!=4||a.auxiliary[1][31]!=9)return 2;
 mergePaletteBank(a,b,30,2,false);
 if(a.auxiliary[0][30]!=0||a.auxiliary[1][31]!=0)return 3;
 std::array<uint8_t,256> mask{};mask[100]=1;
 b.paletteA[20]=0;b.paletteA[21]=55;
 copyPaletteRange(a.paletteA,100,b.paletteA,20,2,&mask);
 if(a.paletteA[100]!=0||a.paletteA[101]!=7)return 4;
 a.paletteA[0]=42;copyPaletteRange(a.paletteA,1,a.paletteA,0,3);
 if(a.paletteA[3]!=42)return 5;
 auto before=a.paletteA;
 try{copyPaletteRange(a.paletteA,255,b.paletteA,0,2);return 6;}catch(const std::out_of_range&){}
 if(a.paletteA!=before)return 7;
 try{copyPaletteRange(a.paletteA,0,b.paletteA,256,1);return 8;}catch(const std::out_of_range&){}
 copyPaletteRange(a.paletteA,256,b.paletteA,256,0);
 std::cout<<"Palette bank tests passed\n";
}
