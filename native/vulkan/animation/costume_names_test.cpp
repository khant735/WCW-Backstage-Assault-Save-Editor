#include "wcw_costume_names.hpp"
#include <fstream>
#include <iterator>
#include <iostream>
int main(int argc,char** argv) {
 if(argc!=2) return 1;
 std::ifstream f(argv[1],std::ios::binary);
 if(!f) return 2;
 std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});
 auto names=wcw::decodeCostumeNames(b);
 if(names[19][1]!="SLAPNUTS" || names[23][3]!="BIG SEXY" || names[48][1]!="WOLFPAC STING" || names[0][0]!="BLACK HOT PANTS") return 3;
 for(const auto& row:names) for(const auto& name:row) if(name.empty()) return 4;
 b.resize(100);
 try { wcw::decodeCostumeNames(b); return 5; } catch(const std::runtime_error&) {}
 std::cout<<"256 costume names validated\n";
}
