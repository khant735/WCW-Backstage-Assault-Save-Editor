#pragma once
#include "roster_core.hpp"
#include "roster_names.hpp"
#include <string>
#include <vector>

namespace wcw {
enum class UnlockKind { Wrestlers, Costumes, Arenas };

// Source: resources/unlocks/costume_locks.csv, FLUFF 800DEE14 / 8010EB04.
// Slots are zero-based; slots in the same group share one restriction bit.
struct CostumeLock { int internal_id, slot; const wchar_t* name; };
inline constexpr CostumeLock costume_locks[] = {
    {4, 0, L"GREEN CAMO"},
    {4, 1, L"YELLOW CAMO"},
    {5, 3, L"nWo BRET"},
    {12, 2, L"CREATIVE CONTROL BLACK"},
    {12, 3, L"CREATIVE CONTROL GRAY"},
    {18, 2, L"CLASSIC RED"},
    {18, 3, L"CLASSIC YELLOW"},
    {19, 3, L"nWo JARRETT"},
    {34, 2, L"SKYE BLACK BIKINI"},
    {34, 3, L"SKYE RED BIKINI"},
    {37, 2, L"CLASSIC REY GREEN"},
    {37, 3, L"CLASSIC REY BLACK"},
    {39, 2, L"CREATIVE CONTROL BLACK"},
    {39, 3, L"CREATIVE CONTROL GRAY"},
    {40, 2, L"nWo HALL"},
    {41, 2, L"nWo STEINER"},
    {48, 2, L"CLASSIC WHITE"},
    {48, 3, L"CLASSIC GREEN"},
    {50, 3, L"BLACK JACKET"},
};
inline constexpr const wchar_t* arena_names[] = {
    L"Truck Arena", L"Bathrooms", L"The Block", L"Media Center",
    L"Locker Rooms", L"Loading Bay", L"Parking Garage"
};

struct UnlockRow {
    int id;
    std::size_t offset;
    unsigned mask;
    std::wstring label;
};
inline std::wstring two_digits(int n) { return (n<10?L"0":L"")+std::to_wstring(n); }

inline std::vector<UnlockRow> unlock_rows(UnlockKind kind) {
    std::vector<UnlockRow> rows;
    if(kind==UnlockKind::Wrestlers) {
        for(int row=0;row<64;++row) {
            int id=roster_lock_ids[row];
            rows.push_back({id, std::size_t(0x280+id/8), 1u<<(id%8),
                two_digits(id)+L" "+roster_names[row]+L" ["+two_digits(row)+L"]"});
        }
    } else if(kind==UnlockKind::Costumes) {
        for(int id:costume_groups) {
            auto row=costume_roster_index(id);
            std::wstring label=two_digits(id)+L" "+roster_names[row]+L" ["+two_digits(row)+L"] - ";
            bool first=true;
            for(auto c:costume_locks) if(c.internal_id==id) {
                if(!first) label+=L" / ";
                first=false;
                label+=std::to_wstring(c.slot)+L": "+c.name;
            }
            rows.push_back({id, std::size_t(0x288+id/8), 1u<<(id%8), std::move(label)});
        }
    } else {
        for(int i=0;i<7;++i) rows.push_back({i,0x292,1u<<i,arena_names[i]});
    }
    return rows;
}
inline bool available(const Save& source,const UnlockRow& row) {
    return (source.at(row.offset)&row.mask)==0;
}
// Dialog working state. No save bytes are touched until apply(). Restoration
// reads only the displayed flags from the original loaded save.
class UnlockEdit {
public:
    explicit UnlockEdit(UnlockKind kind,const Save& current)
        : rows(unlock_rows(kind)), checked(rows.size()) { restore(current); }
    void restore(const Save& original) {
        for(std::size_t i=0;i<rows.size();++i) checked[i]=available(original,rows[i]);
    }
    void unlock_all() { std::fill(checked.begin(),checked.end(),true); }
    bool apply(Save& target) const {
        Save staged=target;
        for(std::size_t i=0;i<rows.size();++i) {
            const auto& row=rows[i];
            auto& byte=staged.at(row.offset);
            byte=static_cast<std::uint8_t>((byte&~row.mask)|(checked[i]?0u:row.mask));
        }
        if(staged==target) return false;
        target=staged;
        return true;
    }
    const std::vector<UnlockRow> rows;
    std::vector<bool> checked;
};
}
