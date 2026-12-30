#include "../Source/UnrealDock/DockMarkerCore.h"
#include <cassert>
#include <cstdio>
#include <fstream>
using namespace DockMarkers;
constexpr int W=640,H=480;
using Frame=std::vector<uint8_t>;
void rect(Frame& f,int x,int y,int w,int h,int r,int g,int b){for(int yy=y;yy<y+h;yy++)for(int xx=x;xx<x+w;xx++){int i=(yy*W+xx)*4;f[i]=b;f[i+1]=g;f[i+2]=r;f[i+3]=255;}}
Frame scene(int leftY=200,int rightY=200,bool left=true,bool right=true){
 Frame f(W*H*4);rect(f,0,0,W,H,210,205,190);
 rect(f,140,leftY-50,80,100,60,60,60);rect(f,280,rightY-50,80,100,60,60,60);
 if(left)rect(f,165,leftY-20,30,40,225,220,205);
 if(right)rect(f,305,rightY-20,30,40,35,65,145);
 return f;
}
int main(int argc,char** argv){
 auto f=scene();auto first=Detect(f.data(),W,H);assert(first.anchored&&first.patches[0].visible&&first.patches[1].visible);
 assert(std::abs(first.patches[0].x-179.5f)<1&&std::abs(first.patches[1].x-319.5f)<1);
 f=scene(110,300);auto moved=Detect(f.data(),W,H,first);
 assert(moved.patches[0].visible&&moved.patches[1].visible&&moved.patches[0].y<120&&moved.patches[1].y>290);
 f=scene(110,300,false);auto covered=Detect(f.data(),W,H,first);assert(!covered.patches[0].visible&&covered.patches[1].visible);
 rect(f,30,170,70,90,55,55,55);rect(f,50,195,30,40,225,220,205);
 auto distractor=Detect(f.data(),W,H,first);assert(!distractor.patches[0].visible&&distractor.patches[1].visible);
 f=scene(300,100);auto recovered=Detect(f.data(),W,H,covered);assert(recovered.patches[0].visible&&recovered.patches[1].visible&&recovered.patches[0].y>290);
 for(auto& c:f)c=uint8_t(c*.85f);auto shadow=Detect(f.data(),W,H,first);assert(shadow.patches[0].visible&&shadow.patches[1].visible);
 f=scene();rect(f,140,300,80,100,60,60,60);rect(f,165,330,30,40,225,220,205);
 auto ambiguous=Detect(f.data(),W,H,first);assert(!ambiguous.patches[0].visible&&ambiguous.patches[1].visible);
 std::puts("PASS: fixed color identity, independent travel, occlusion, distractor rejection, reacquisition, brightness change, ambiguity rejection");
 if(argc>1){Frame real(W*H*4);std::ifstream in(argv[1],std::ios::binary);in.read(reinterpret_cast<char*>(real.data()),real.size());assert(in.gcount()==real.size());
  for(int side=0;side<2;side++){auto candidates=Find(real.data(),W,H,side==0);for(const auto& p:candidates)std::printf("candidate %s: %.1f %.1f area %.0f contrast %.2f\n",side==0?"WHITE":"BLUE",p.x,p.y,p.area,p.contrast);}
  const auto result=Detect(real.data(),W,H);assert(result.anchored&&result.patches[0].visible&&result.patches[1].visible);
  std::printf("Actual camera frame: WHITE left %.1f %.1f; BLUE right %.1f %.1f\n",result.patches[0].x,result.patches[0].y,result.patches[1].x,result.patches[1].y);
 }
}
