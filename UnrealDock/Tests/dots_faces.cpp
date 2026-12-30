#include "../Source/UnrealDock/DockDots.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
static std::vector<uint8_t> Read(const char* file){std::ifstream f(file,std::ios::binary);std::vector<uint8_t> p((std::istreambuf_iterator<char>(f)),{});assert(p.size()==640*480*4);return p;}
int main(int argc,char** argv){
 assert(argc==4);auto neutral=Read(argv[1]);auto n=DockDots::FindPatterns(neutral.data(),640,480);
 std::array<DockDots::Pattern,2> anchors={DockDots::Select(n,304,305,640),DockDots::Select(n,222,201,640)};
 assert(anchors[0].visible&&anchors[1].visible);
 // Real simultaneous end-stop and reverse-idle views. The latter exposes
 // two faces of each grip; an alternative face must not hide both handles.
 for(int view=2;view<4;view++){
  const auto original=Read(argv[view]);auto previous=anchors;
  for(float light:{1.f,.95f,1.05f,1.f}){
   auto p=original;for(size_t i=0;i<p.size();i++)if(i%4!=3)p[i]=uint8_t(std::min(255.f,p[i]*light));
   auto found=DockDots::FollowPair(DockDots::FindPatterns(p.data(),640,480),anchors,previous,640);
   std::cerr<<"view "<<view<<" light "<<light<<": "<<found[0].visible<<" "<<found[0].x<<","<<found[0].y<<" / "<<found[1].visible<<" "<<found[1].x<<","<<found[1].y<<"\n";
   assert(found[0].visible&&found[1].visible&&!DockDots::SharesDot(found[0],found[1]));
   if(view==2){assert(found[0].x>130&&found[0].x<165&&found[0].y>350&&found[0].y<380);assert(found[1].x>90&&found[1].x<115&&found[1].y>285&&found[1].y<315);}
   else {assert(found[0].x>430&&found[0].x<460&&found[0].y>180&&found[0].y<210);assert(found[1].x>370&&found[1].x<395&&found[1].y>90&&found[1].y<120);}
   previous=found;
  }
 }
 std::cout<<"PASS: both grips at full forward and reverse idle, with adjacent faces and exposure changes.\n";
}
