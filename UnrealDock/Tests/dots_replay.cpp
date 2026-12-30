#include "../Source/UnrealDock/DockDots.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
struct Box{float x0,y0,x1,y1;};
int main(int argc,char**argv){
 assert(argc==2);
 // Independently inspected grip bounds in the user's Oct 21 movement recording.
 // Positions inside a hand-covered grip may be rejected; visible results must stay on that grip.
 const std::map<int,std::array<Box,2>> bounds={
 {0,{{{270,260,345,350},{170,125,265,255}}}},
 {9,{{{110,325,185,430},{170,125,265,255}}}},
 {27,{{{110,325,185,430},{175,120,260,245}}}},
 {54,{{{100,325,185,435},{50,240,130,335}}}},
 {90,{{{120,320,220,430},{170,125,265,255}}}},
 {126,{{{420,125,475,185},{170,125,265,255}}}},
 {135,{{{240,260,335,365},{170,125,265,255}}}},
 {144,{{{270,265,345,350},{65,250,135,340}}}},
 {153,{{{270,265,345,350},{335,65,415,175}}}},
 {180,{{{265,260,345,355},{170,125,265,255}}}}};
 std::array<DockDots::Pattern,2> anchors,previous;int visible[2]={0,0};
 for(int frame=0;frame<226;frame++){
  std::ifstream f(std::string(argv[1])+"/"+std::to_string(frame)+".bgra",std::ios::binary);std::vector<uint8_t> p((std::istreambuf_iterator<char>(f)),{});assert(p.size()==640*480*4);
  const auto patterns=DockDots::FindPatterns(p.data(),640,480);
  if(frame==0){anchors={DockDots::Select(patterns,304,305,640),DockDots::Select(patterns,222,201,640)};previous=anchors;assert(anchors[0].visible&&anchors[1].visible);}
  const auto result=DockDots::FollowPair(patterns,anchors,previous,640);
  if(result[0].visible&&result[1].visible)assert(!DockDots::SharesDot(result[0],result[1]));
  for(int side=0;side<2;side++)if(result[side].visible){
   previous[side]=result[side];visible[side]++;
   if(bounds.count(frame)){const auto b=bounds.at(frame)[side];assert(result[side].x>=b.x0&&result[side].x<=b.x1&&result[side].y>=b.y0&&result[side].y<=b.y1);}
  }
  if(frame==0||frame==9||frame==90||frame==126||frame==144||frame==153||frame==180)assert(result[0].visible&&result[1].visible);
 }
 std::cout<<"PASS: recorded forward/reverse examples remain on their own grips; no shared stickers. Located "<<visible[0]<<" LEFT and "<<visible[1]<<" RIGHT of 226 replay frames.\n";
}
