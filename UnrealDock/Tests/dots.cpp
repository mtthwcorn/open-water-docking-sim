#include "../Source/UnrealDock/DockDots.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace DockDots;
int main(int argc,char**argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> pixels((std::istreambuf_iterator<char>(f)),{});assert(pixels.size()==640*480*4);
 const auto patterns=FindPatterns(pixels.data(),640,480);
 const auto left=Select(patterns,398,163,640),right=Select(patterns,462,227,640);
 assert(left.visible&&right.visible&&std::hypot(left.x-right.x,left.y-right.y)>60);
 assert(Follow(patterns,left,left,right,640).visible);assert(Follow(patterns,right,right,left,640).visible);
 // Independent full-range motion along each grip's lane preserves identity.
 const float gap=std::hypot(right.x-left.x,right.y-left.y),vx=-(right.y-left.y)/gap,vy=(right.x-left.x)/gap;
 auto previous=left;
 for(int step=-100;step<=100;step+=5){auto moved=left;moved.x+=vx*step;moved.y+=vy*step;std::vector<Pattern> scene={right,moved};const auto tracked=Follow(scene,left,previous,right,640);assert(tracked.visible&&std::hypot(tracked.x-moved.x,tracked.y-moved.y)<.1);assert(Follow(scene,right,right,left,640).visible);previous=tracked;}
 // A plausible competing pattern is treated as ambiguous, not a guess.
 auto competing=left;competing.x+=vx*20;competing.y+=vy*20;
 assert(!Follow({left,competing,right},left,left,right,640).visible);
 // Cover any single real sticker: its handle must be lost, other remains visible.
 for(int side=0;side<2;side++)for(int dot=0;dot<3;dot++){
  auto covered=pixels;const auto target=side?right:left,other=side?left:right;const auto d=target.dots[dot];
  for(int y=int(d.y)-7;y<=int(d.y)+7;y++)for(int x=int(d.x)-7;x<=int(d.x)+7;x++)for(int c=0;c<3;c++)covered[(y*640+x)*4+c]=70;
  const auto seen=FindPatterns(covered.data(),640,480);
  const auto pair=FollowPair(seen,{target,other},{target,other},640);
  assert(!pair[0].visible);assert(pair[1].visible);
 }
 auto dim=pixels;for(size_t i=0;i<dim.size();i++)if(i%4!=3)dim[i]=uint8_t(dim[i]*.85f);
 const auto darker=FindPatterns(dim.data(),640,480);assert(Follow(darker,left,left,right,640).visible);assert(Follow(darker,right,right,left,640).visible);
 assert(!Follow({right},left,left,right,640).visible);assert(Follow(patterns,left,{},right,640).visible);
 std::cout<<"PASS: real neutral frame, independent motion, ambiguity, six occlusions, dim light, reacquisition. Physical motion still needs verification.\n";
}
