#pragma once
#include <array>
namespace wcw {
// One menu command and one function key per independently opened tool window.
struct ViewerTool { unsigned function_key, command; const wchar_t* label; };
inline constexpr std::array<ViewerTool,6> viewer_tools{{
    {2, 905, L"Renderer (F2)"},
    {3, 906, L"VSync (F3)"},
    {4, 904, L"Texture filtering (F4)"},
    {5, 901, L"Benchmark (F5)"},
    {6, 902, L"Camera controls (F6)"},
    {11,907, L"Display (F11)"},
}};
constexpr unsigned viewer_tool_command(unsigned function_key){
    for(auto tool:viewer_tools)if(tool.function_key==function_key)return tool.command;
    return 0;
}
}
