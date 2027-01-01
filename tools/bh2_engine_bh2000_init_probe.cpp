#include "core/bh2_engine.hpp"
#include "platform/fs.hpp"
#include <cstdio>
int main(int c,char**v){ if(c<2)return 2; bh2::fs::Init(v[1]); bh2::core::Bh2StartSettings s=bh2::core::Bh2StartSettings::Default(1); s.Sound=false; s.WindowSize=640; std::printf("constructing Bh2Engine with BH2000 root...\n"); std::fflush(stdout); auto e=std::make_unique<bh2::core::Bh2Engine>(s,1); std::printf("diags=%zu\\n",e->LoadDiagnostics.size()); for(size_t di=0;di<e->LoadDiagnostics.size() && di<20;di++) std::printf("DIAG: %s\\n",e->LoadDiagnostics[di].c_str()); std::printf("constructed! status=%d level=%d\n",e->gamestatus,e->level); e->ApplyPortSettings(0,0,0,false); bh2::core::Bh2FrameInput in; e->Frame(in); int vc=0; for(auto&o:e->Object) if(o.Visible==1) ++vc; std::printf("polycount=%d visibleCount=%d visible0=%d visible37=%d dptr0=%d dptr37=%d diags=%zu\n",e->polycount,vc,e->Object[0].Visible,e->Object[37].Visible,e->Object[0].DataPtr,e->Object[37].DataPtr,e->LoadDiagnostics.size()); std::printf("frame ok, outcome=%d/%d draws=%zu sorted=%zu aborted=%d rejected=%d lights=%d\n",e->Outcome().GameStatus,e->Outcome().Level,e->RenderList.Draws.size(),e->RenderList.Sorted.size(),e->RenderList.Aborted?1:0,e->RenderList.RejectedObjects,(int)e->RenderList.Lights.size()); return 0; }







