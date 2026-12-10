#pragma once
#include <cstdint>
namespace wcw {
// FLUFF.OVR EB D5C dispatch, jump table 800BA34C.
// These describe special processing, not the entire composition pass.
enum class PupFlagAction { Default, Masked, MirroredMasked, SpecialEB460,
 SpecialEB624, SpecialE9A30, SpecialEB6E0, SkipSpecial, SpecialEB4F0 };
constexpr PupFlagAction pup_flag_action(std::uint8_t flag){
 switch(flag&0x7f){
 case 1:return flag&0x80?PupFlagAction::MirroredMasked:PupFlagAction::Masked;
 case 2:return PupFlagAction::SpecialEB460;
 case 3:return PupFlagAction::SpecialEB624;
 case 4:return PupFlagAction::SpecialE9A30;
 case 5:return PupFlagAction::SpecialEB6E0;
 case 6:return PupFlagAction::SkipSpecial;
 case 7:return PupFlagAction::SpecialEB4F0;
 default:return PupFlagAction::Default;
 }
}
static_assert(pup_flag_action(0x81)==PupFlagAction::MirroredMasked);
static_assert(pup_flag_action(0x80)==PupFlagAction::Default);
static_assert(pup_flag_action(7)==PupFlagAction::SpecialEB4F0);
}
