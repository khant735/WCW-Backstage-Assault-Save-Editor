#include "roster_costume_labels.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed line "<<__LINE__<<"\n";return 1;}}while(false)
int main() {
    using namespace wcw;
    const std::optional<CostumeNames> missing;
    unsigned checked=0;
    for(int row=0;row<64;++row) {
        CHECK(researched_costume_ids[row]==roster_lock_ids[row]);
        for(int slot=0;slot<4;++slot) {
            auto label=roster_costume_label(row,slot,missing);
            CHECK(!label.empty()&&label==researched_costume_labels[row][slot]);
            CHECK(retained_costume_slot(slot)==slot);
            ++checked;
        }
    }
    CHECK(checked==256&&retained_costume_slot(-1)==0&&retained_costume_slot(4)==0);
    CHECK(roster_costume_label(0,0,missing)=="BLACK HOT PANTS");
    CHECK(roster_costume_label(1,0,missing)=="RED LOGO");
    CHECK(roster_costume_label(30,0,missing)=="YELLOW TRUNKS");
    CHECK(roster_costume_label(30,1,missing)=="SLAPNUTS");
    CHECK(roster_costume_label(30,2,missing)=="YELLOW SHIRT");
    CHECK(roster_costume_label(30,3,missing)=="nWo JARRETT");
    CHECK(roster_costume_label(34,3,missing)=="BIG SEXY");
    CHECK(roster_costume_label(58,1,missing)=="WOLFPAC STING");
    CHECK(roster_costume_label(47,2,missing)=="CLASSIC REY GREEN");
    CHECK(roster_costume_label(4,3,missing)=="BOOKER T. RED");
    std::optional<CostumeNames> override_names{CostumeNames{}};
    (*override_names)[30][1]="DISC SLOT 1";
    CHECK(roster_costume_label(30,1,override_names)=="DISC SLOT 1");
    CHECK(roster_costume_label(30,0,override_names)=="YELLOW TRUNKS");
    CHECK(roster_costume_label(34,1,override_names)=="CLASSIC BLACK");
    try { roster_costume_label(64,0,missing);return 2; }catch(const std::invalid_argument&){}
    try { roster_costume_label(0,4,missing);return 3; }catch(const std::invalid_argument&){}
    std::cout<<"256 named slots, archive/internal ID mapping, selection retention and disc override verified\n";
}
