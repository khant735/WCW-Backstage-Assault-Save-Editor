#include "wcw_caw_menu_names.hpp"
#include <fstream>
#include <iterator>
#include <iostream>
#include <set>
int main(int argc,char** argv) {
 if(argc!=2) return 1;
 std::ifstream f(argv[1],std::ios::binary);
 if(!f) return 2;
 std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});
 auto entries=wcw::decodeCawMenuNames(b);
 std::set<std::string> categories;
 for(const auto& e:entries) categories.insert(e.category);
 if(entries.size()!=899 || categories.size()!=37) return 3;
 b.resize(100);
 try { wcw::decodeCawMenuNames(b); return 4; } catch(const std::runtime_error&) {}
 std::cout<<"899 menu entries, 37 categories validated\n";
}
