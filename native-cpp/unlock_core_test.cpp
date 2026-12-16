#include "unlock_core.hpp"
#include "save_io.hpp"
#include <iostream>
#define CHECK(x) do { if(!(x)){std::cerr<<"Failed line "<<__LINE__<<"\n";return 1;} } while(false)
int main() {
    using namespace wcw;
    Save original{};
    for(std::size_t i=0;i<original.size();++i)original[i]=static_cast<std::uint8_t>(i*137+73);
    repair(original);
    const std::array kinds{UnlockKind::Wrestlers,UnlockKind::Costumes,UnlockKind::Arenas};
    for(auto kind:kinds) {
        auto current=original;
        UnlockEdit edit(kind,current);
        CHECK(edit.rows.size()==(kind==UnlockKind::Wrestlers?64:kind==UnlockKind::Costumes?12:7));
        CHECK(!edit.apply(current));
        CHECK(current==original);
        for(std::size_t i=0;i<edit.rows.size();++i) {
            UnlockEdit single(kind,original);
            auto row=single.rows[i];
            single.checked[i]=!single.checked[i];
            auto s=original, expected=original;
            expected[row.offset]^=static_cast<std::uint8_t>(row.mask);
            CHECK(single.apply(s));
            CHECK(s==expected);
            CHECK(checksums_valid(s));
            // Restore only this domain, preserving changes outside it.
            s[0x208]^=1;
            expected=original;expected[0x208]^=1;
            single.restore(original);
            CHECK(single.apply(s));
            CHECK(s==expected);
        }
        edit.unlock_all();
        CHECK(current==original); // staging / cancellation never mutates
        auto expected=original;
        for(auto row:edit.rows)expected[row.offset]&=static_cast<std::uint8_t>(~row.mask);
        edit.apply(current);
        CHECK(current==expected);
        CHECK(checksums_valid(current));
        CHECK(!edit.apply(current));
        edit.restore(original);
        edit.apply(current);
        CHECK(current==original);
    }
    auto roster=unlock_rows(UnlockKind::Wrestlers);
    CHECK(roster[30].id==19 && roster[30].offset==0x282 && roster[30].mask==8);
    CHECK(roster[62].id==52 && roster[39].id==56);
    CHECK(roster[12].id==59 && roster[17].id==2);
    auto costumes=unlock_rows(UnlockKind::Costumes);
    CHECK(std::size(costume_locks)==19);
    CHECK(costumes[4].id==19 && costumes[4].offset==0x28a && costumes[4].mask==8);
    CHECK(costumes[4].label.find(L"3: nWo JARRETT")!=std::wstring::npos);
    CHECK(costumes[2].label.find(L"DON HARRIS")!=std::wstring::npos);
    CHECK(costumes[2].label.find(L"CUSTOM A")==std::wstring::npos);
    CHECK(costumes[0].label.find(L"0: GREEN CAMO")!=std::wstring::npos);
    CHECK(costumes[0].label.find(L"1: YELLOW CAMO")!=std::wstring::npos);
    auto arenas=unlock_rows(UnlockKind::Arenas);
    CHECK(arenas[4].mask==0x10 && arenas[5].mask==0x20);
    Save s{}; s.fill(255);
    UnlockEdit edit(UnlockKind::Arenas,s);edit.unlock_all();edit.apply(s);
    CHECK(s[0x292]==0x80 && s[0x42b]==255 && s[0x3ba]==255);
    return 0;
}
