#pragma once
#include <cstdint>
#include <stdexcept>
namespace wcw {
enum class TextureFilter : uint32_t { Nearest=0, Bilinear=1, Bicubic=2 };
constexpr bool valid_texture_filter(unsigned value){return value<=2;}
inline TextureFilter texture_filter_from(unsigned value){
 if(!valid_texture_filter(value))throw std::invalid_argument("Invalid texture filter");
 return static_cast<TextureFilter>(value);
}
constexpr TextureFilter next_texture_filter(TextureFilter mode){
 return static_cast<TextureFilter>((static_cast<unsigned>(mode)+1)%3);
}
constexpr const wchar_t* texture_filter_name(TextureFilter mode){
 switch(mode){
 case TextureFilter::Nearest:return L"Nearest Neighbour";
 case TextureFilter::Bilinear:return L"Bilinear";
 case TextureFilter::Bicubic:return L"Bicubic";
 }
 return L"Unknown";
}
// Keep the existing 68-byte push-constant layout: bit 0 is picking,
// bits 1-2 are the sampling mode. Legacy shaders only receive 0 or 1.
constexpr uint32_t texture_filter_flags(bool picking,TextureFilter mode){
 return (picking?1u:0u)|(static_cast<uint32_t>(mode)<<1);
}
}
