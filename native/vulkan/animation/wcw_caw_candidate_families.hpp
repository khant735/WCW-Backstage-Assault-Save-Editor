#pragma once
#include <string_view>
#include <array>
#include <utility>
namespace wcw {
// Catalogue-derived candidates only; not verified runtime selection rules.
inline constexpr std::pair<std::string_view,std::string_view> cawCandidateFamilies[]={
{"PANTS","pants0"},{"SHIRT","tshir0"},{"BOOTS","boots0"},{"L ARM TATTOO","tatar0"},{"FACIAL HAIR","faceh0"},{"MASKS / PAINT","masks0"},{"BACK TATTOO","tatba0"},{"TORSO","abs__0"},{"CHEST TATTOO","tatch0"},{"L LEG TATTOO","tatle0"},{"SHIRT LOGO","lgoch0"},{"HEADGEAR","headb0"},{"WRIST TAPE","armmi0"},{"GLOVES","glove0"},{"PANT PATTERN","pantp0"},{"NECKTIE","neckt0"},{"BELT","belts0"},{"SUNGLASSES","glass0"},{"JACKET","jacke0"},{"L KNEEPAD","kneep0"},{"R KNEEPAD","kneep1"},{"PIERCING","earri0"},{"BANGS","bangs0"},{"BACK OF NECK","tatne0"},{"ELBOW PADS","elbwp0"},{"ARM BANDS","armba0"},{"PANTS LOGO","lgobu0"}};
inline std::string_view cawCandidateFamily(std::string_view category) {
 for(auto p:cawCandidateFamilies) if(p.first==category) return p.second;
 return {};
}
}
