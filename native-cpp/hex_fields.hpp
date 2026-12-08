#pragma once
#include <string>
#include <cstddef>
namespace wcw {
struct HexField {std::size_t start,end;const wchar_t* category;std::wstring name;unsigned rgb;};
inline HexField hex_field(std::size_t o){
    static const HexField fixed[]={
        {0,96,L"Header",L"Save header",0x475569},{96,512,L"Icon",L"Icon palette and frames",0x7e22ce},
        {512,514,L"CRC",L"General CRC",0xb91c1c},{514,528,L"Settings",L"General settings / format",0x854d0e},
        {640,648,L"Unlocks",L"Wrestler flags",0x15803d},{648,656,L"Unlocks",L"Costume flags",0x15803d},
        {656,658,L"Unlocks",L"Move flags (research)",0x15803d},{658,659,L"Unlocks",L"Arena flags",0x15803d},
        {0x298,0x29c,L"Progression?",L"Progression mask A (bits 0–31)",0x0f766e},
        {0x29c,0x2a0,L"Progression?",L"Progression mask B (bits 32–63)",0x0f766e},
        {0x3b8,0x3ba,L"Progression?",L"Resettable 16-bit field",0x0f766e},
        {0x3ba,0x3bc,L"Progression?",L"Indexed 16-bit bitmask",0x0f766e},
        {0x3bc,0x3be,L"Progression?",L"16-bit accumulator",0x0f766e},
        {0x424,0x428,L"Progression?",L"32-bit accumulator (+250 / +600)",0x0f766e},
        {0x428,0x42b,L"Progression?",L"Candidate title holders",0x0f766e},
        {0x42b,0x437,L"Progression?",L"Candidate state fields",0x0f766e},
        {0x478,0x480,L"Progression?",L"Candidate packed state",0x0f766e},
        {0x500,0x502,L"CRC",L"CAW CRC",0xb91c1c},{0x502,0x504,L"Header",L"CAW format",0x475569},
        {0x21c4,0x2200,L"Padding?",L"CAW trailing bytes",0x64748b},{0x2200,0x4000,L"Padding?",L"Trailing region (unverified)",0x64748b}};
    if(o>=0x204&&o<0x20c){const wchar_t* names[]={L"Speech Volume",L"Music Volume",L"Crowd Volume",L"Sound FX"};return {o,o+1,L"Settings",std::wstring(names[(o-0x204)%4])+(o<0x208?L" - internal value":L" - slider position"),0x854d0e};}
    if(o>=0x3be&&o<0x424){auto i=(o-0x3be)/2,a=0x3be+i*2;return {a,a+2,L"Progression?",L"Progression table entry "+std::to_wstring(i+1)+L"/51",0x0f766e};}
    if(o>=0x2a0&&o<0x3b8){auto i=(o-0x2a0)/28,a=0x2a0+i*28;return {a,a+28,L"Scores",L"Hall of Champions record "+std::to_wstring(i+1),0xc2410c};}
    if(o>=0x504&&o<0x21c4){auto i=(o-0x504)/0x398,a=0x504+i*0x398;static const HexField rel[]={{0,44,L"Identity",L"Names",0x1d4ed8},{0x30,0x34,L"Identity",L"ID / state / points",0x1d4ed8},{0x36,0x16c,L"Moveset",L"Moveset",0x4338ca},{0x16c,0x171,L"Attributes",L"Attributes",0x4d7c0f},{0x171,0x19b,L"Appearance",L"Selectors",0xbe185d},{0x1a0,0x398,L"Appearance",L"Parameter storage",0xbe185d}};for(auto f:rel)if(o-a>=f.start&&o-a<f.end){f.start+=a;f.end+=a;f.name=L"CAW "+std::to_wstring(i+1)+L": "+f.name;return f;}}
    for(auto f:fixed)if(o>=f.start&&o<f.end)return f;
    return {o,o+1,L"Unknown",L"Unknown",0x737373};
}
}
