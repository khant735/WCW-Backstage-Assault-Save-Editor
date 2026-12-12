#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace wcw {
// The CAW menu IDs are not the model IDs consumed by SLUS 0x8001A754.
// Replay source: USA FLUFF.OVR 0x800BD76C and 0x800E89F4.
inline constexpr std::array<std::uint8_t,8> body_menu_to_native{1,5,3,1,2,4,7,6};
inline constexpr std::array<std::uint8_t,32> hair_menu_to_native{
    0,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,
    0,2,0,0,0,20,21,22,23,24,25,26,27,28,29,20
};
inline constexpr std::uint32_t large_women_mask=0x40000000u;
inline constexpr std::uint32_t tiny_mode_mask=0x20000000u;
struct NativeAppearanceIds {
    std::uint8_t body, hair;
    std::uint32_t scale_multiplier_q16;
};
constexpr NativeAppearanceIds apply_native_body_cheats(
    std::uint8_t native_body,std::uint8_t native_hair,std::uint32_t flags=0) {
    // SLUS_012.74 0x80014874–0x800148A8: runtime fields only.
    if ((flags&large_women_mask) && (native_body==6 || native_body==7)) {
        native_body=4; native_hair=6;
    }
    // GAME.OVR 0x800B2CA0–0x800B2CD0: later uniform scale multiplier.
    return {native_body,native_hair,(flags&tiny_mode_mask)?0x8000u:0x10000u};
}
inline NativeAppearanceIds resolve_native_appearance(
    std::span<const std::uint8_t> preset,std::uint32_t flags=0) {
    if(preset.size()!=246 || preset[0]>=body_menu_to_native.size()
        || preset[3]>=hair_menu_to_native.size())
        throw std::invalid_argument("Invalid costume body/hair selector");
    return apply_native_body_cheats(body_menu_to_native[preset[0]],
        hair_menu_to_native[preset[3]],flags);
}
}
