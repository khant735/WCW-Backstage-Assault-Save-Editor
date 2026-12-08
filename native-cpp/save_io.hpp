#pragma once
#include "save_core.hpp"
#include <filesystem>
#include <fstream>
namespace wcw {
inline Save load_save(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    Save data{};
    if(!in.read(reinterpret_cast<char*>(data.data()),data.size()) ||
       in.peek()!=std::char_traits<char>::eof() || in.bad())
        throw std::runtime_error("Expected exactly 16384 save bytes");
    return data;
}
inline bool checksums_valid(const Save& data) {
    auto copy=data; repair(copy);
    for(auto r:regions)
        if(copy[r[0]]!=data[r[0]] || copy[r[0]+1]!=data[r[0]+1]) return false;
    return true;
}
// Export only to a new path; original save remains unchanged.
// Caller must use a private destination directory (not a concurrent writer).
inline void export_save(const std::filesystem::path& path,const Save& source) {
    if(std::filesystem::exists(std::filesystem::symlink_status(path)))
        throw std::runtime_error("Destination already exists");
    auto data=source; repair(data);
    std::ofstream out(path,std::ios::binary);
    if(!out) throw std::runtime_error("Cannot create save");
    out.write(reinterpret_cast<const char*>(data.data()),data.size());
    out.close();
    if(!out) throw std::runtime_error("Save write failed; destination may be incomplete");
}
}
