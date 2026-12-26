#include "bh2000/bh2000_world.hpp"
#include <cstdio>
int main(int argc,char**argv){
 if(argc<2) return 2;
 bh2000::WorldData w; std::string e;
 if(!bh2000::LoadBh2000World(argv[1],w,e)){std::printf("FAIL %s\n",e.c_str());return 1;}
 std::printf("static batches=%zu barge batches=%zu\n",w.staticBatches.size(),w.bargeBatches.size());
 size_t tv=0; for(auto&b:w.staticBatches){std::printf("static tex=%d verts=%zu\n",b.textureIndex,b.verts.size()/12);tv+=b.verts.size()/12;} for(auto&b:w.bargeBatches)std::printf("barge tex=%d verts=%zu\n",b.textureIndex,b.verts.size()/12);
 std::printf("total static verts=%zu\n",tv); return 0;
}
