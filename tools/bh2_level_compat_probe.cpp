#include "core/bh2_level.hpp"
#include <cstdio>
#include <fstream>
#include <vector>
int main(int argc,char**argv){int ok=0;for(int i=0;i<=60;i++){char n[32];std::snprintf(n,sizeof(n),"Level_%02d",i);std::ifstream f(std::string(argv[1])+"/"+n,std::ios::binary);std::vector<unsigned char>b((std::istreambuf_iterator<char>(f)),{});std::vector<bh2::core::LevelCommand>o;std::string e;if(bh2::core::ParseLevelFile(n,b,o,e))ok++;else std::printf("FAIL %s: %s\n",n,e.c_str());}std::printf("BH2 parser accepted %d/61 BH2000 levels\n",ok);return ok==61?0:1;}
