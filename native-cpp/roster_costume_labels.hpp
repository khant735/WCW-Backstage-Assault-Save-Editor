#pragma once
#include "roster_costume_labels_generated.hpp"
#include "roster_core.hpp"
#include "../native/vulkan/animation/wcw_costume_names.hpp"
#include <optional>
namespace wcw {
// Guard against mixing alphabetical archive rows and game-internal IDs.
static_assert(researched_costume_ids==roster_lock_ids);
inline constexpr int retained_costume_slot(int previous) {
    return previous>=0&&previous<4?previous:0;
}
inline std::string_view roster_costume_label(int row,int slot,const std::optional<CostumeNames>& disc_names) {
    if(row<0||row>=64||slot<0||slot>=4)throw std::invalid_argument("Invalid costume selection");
    // Disc override has already been reordered by wrestler.pch; the
    // generated fallback is likewise in archive row/slot order.
    if(disc_names&&!(*disc_names)[row][slot].empty())return (*disc_names)[row][slot];
    return researched_costume_labels[row][slot];
}
}
