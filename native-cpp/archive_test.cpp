#include "ea_decode.hpp"
#include "resource_export.hpp"
#include "psx_disc.hpp"
#include "roster_composite.hpp"
int main(){
    using wcw::Bytes;
    if(wcw::decode_refpack(Bytes{0x10,0xfb,0,0,3,0xff,65,66,67}).bytes!=Bytes{65,66,67})return 1;
    if(wcw::decode_refpack(Bytes{0x10,0xfb,0,0,4,1,0,65,0xfc}).bytes!=Bytes{65,65,65,65})return 2;
    if(wcw::decode_bpe(Bytes{0x46,0xfb,0,0,2,255,1,128,65,66,128,255,0})!=Bytes{65,66})return 3;
    if(wcw::decode_rle(Bytes{0x4a,0x31,0,4,0x44,65})!=Bytes{65,65,65,65})return 4;
    Bytes big{0xc0,0xfb,0,10,0,1,0,0,14,0,0,1,'a',0,42};
    auto entries=wcw::big_entries(big);
    if(entries.size()!=1||entries[0].name!="a"||entries[0].offset!=14||entries[0].size!=1)return 5;
    try{wcw::decode_refpack(Bytes{0x10,0xfb,0,0,3,0,0,0xfc});return 6;}catch(const std::runtime_error&){}
    wcw::TraversalBudget budget;
    auto tree=wcw::resource_tree("test.big",big,budget);
    if(!tree.error.empty()||tree.children.size()!=1||tree.children[0].original!=Bytes{42})return 7;
    auto decoded=wcw::candidate_decode(Bytes{0x10,0xfb,0,0,1,0xfd,42});
    if(!decoded||decoded->bytes!=Bytes{42}||decoded->provisional)return 8;
    if(wcw::safe_component("../a")!="%2E%2E%2Fa")return 9;
    if(wcw::psx_color(31)!=wcw::Pixel{255,0,0,255}||wcw::psx_color(0)!=wcw::Pixel{0,0,0,0})return 10;
    auto im=wcw::raw_texture(Bytes{31,0,0,124},2,1,4,0,16);
    if(im.pixels[1]!=wcw::Pixel{0,0,255,255})return 11;
    Bytes preset(246);preset[1]=6; preset[0]=7;
    if(wcw::skin_selection(preset)!=std::pair<unsigned,std::string>{2,"SKINT106.pal"})return 12;
    preset[0x40]=0x94;preset[0x41]=0x10;preset[0x42]=0x10;
    if(wcw::colour_parameters(preset,5)[0]!=wcw::Pixel{})return 13;
    auto spans=wcw::partition_costume_layers({"heads001.pup","pants101.pup"},preset);
    if(spans.size()!=11||spans[0].second!=1||spans[9].second!=2)return 14;
    wcw::Image base{2,1,{{255,0,0,255},{0,0,255,255}}};
    wcw::Image overlay{2,1,{{0,255,0,0},{255,255,0,255}}};
    wcw::composite_overlay(base,overlay);
    if(base.pixels[0]!=wcw::Pixel{255,0,0,255}||base.pixels[1]!=wcw::Pixel{255,255,0,255})return 15;
    if(wcw::preview_region({"Legs back",base,{}},true).pixels[0]!=base.pixels[1])return 16;
    return 0;
}
