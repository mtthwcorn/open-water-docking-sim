#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Standalone pixel analysis shared by the Unreal runtime and regression tests.
// Left is the WHITE patch; right is the BLUE patch, independent of camera rotation.
namespace DockMarkers {
struct Patch {
 bool visible=false;
 float x=0,y=0,area=0,length=0,width=0,contrast=0;
 std::array<float,8> corners{};
};
struct State {
 std::array<Patch,2> patches{},anchors{};
 bool anchored=false;
 float axisX=1,axisY=0,spacing=0;
};
inline std::vector<Patch> Find(const uint8_t* p,int w,int h,bool white) {
 std::vector<uint8_t> mask(w*h,0),clean(w*h,0);
 for(int i=0;i<w*h;i++) {
  const float b=p[i*4],g=p[i*4+1],r=p[i*4+2];
  const float hi=std::max({r,g,b}),lo=std::min({r,g,b});
  mask[i]=white ? (lo>70 && (r+g+b)/3>115 && hi-lo<hi*.34f)
                : (b>r*1.25f && b>g*1.04f && b-r>15 && b>35);
 }
 // Remove isolated pixels, preserving the patch boundary and its centroid.
 for(int y=1;y<h-1;y++)for(int x=1;x<w-1;x++) {
  const int i=y*w+x;
  clean[i]=mask[i] && mask[i-1]+mask[i+1]+mask[i-w]+mask[i+w]>=3;
 }
 std::vector<Patch> found;
 std::vector<int> region;
 for(int seed=0;seed<w*h;seed++)if(clean[seed]) {
  region.clear();region.push_back(seed);clean[seed]=0;
  double sx=0,sy=0,sxx=0,syy=0,sxy=0,light=0;
  bool edge=false;
  for(size_t k=0;k<region.size();k++) {
   const int i=region[k],x=i%w,y=i/w;
   sx+=x;sy+=y;sxx+=x*x;syy+=y*y;sxy+=x*y;
   light+=(p[4*i]+p[4*i+1]+p[4*i+2])/3.;
   edge|=x<2||x>=w-2||y<2||y>=h-2;
   const int adjacent[4]={x>0?i-1:-1,x<w-1?i+1:-1,y>0?i-w:-1,y<h-1?i+w:-1};
   for(int j:adjacent)if(j>=0&&clean[j]){clean[j]=0;region.push_back(j);}
  }
  const float n=region.size();
  if(edge||n<70||n>w*h*.045f)continue;
  Patch v;v.x=sx/n;v.y=sy/n;v.area=n;
  const double angle=.5*std::atan2(2*(sxy/n-v.x*v.y),sxx/n-v.x*v.x-(syy/n-v.y*v.y));
  const float ax=std::cos(angle),ay=std::sin(angle),bx=-ay,by=ax;
  float minA=1e9,maxA=-1e9,minB=1e9,maxB=-1e9;
  for(int i:region){const float dx=i%w-v.x,dy=i/w-v.y,a=dx*ax+dy*ay,b=dx*bx+dy*by;minA=std::min(minA,a);maxA=std::max(maxA,a);minB=std::min(minB,b);maxB=std::max(maxB,b);}
  v.length=maxA-minA+1;v.width=maxB-minB+1;
  const float ratio=v.length/v.width,fill=n/(v.length*v.width);
  if(ratio>5||ratio<.2f||fill<.52f||std::min(v.length,v.width)<5)continue;
  const float a[4]={minA,maxA,maxA,minA},b[4]={minB,minB,maxB,maxB};
  for(int k=0;k<4;k++){v.corners[k*2]=v.x+a[k]*ax+b[k]*bx;v.corners[k*2+1]=v.y+a[k]*ay+b[k]*by;}
  // A white patch must sit on a darker grip. Bright desk and paper fragments
  // usually lack that surrounding contrast even if they have a suitable size.
  int samples=0,dark=0;
  const float offset=std::max(4.f,std::min(v.length,v.width)*.18f);
  for(int side=0;side<4;side++)for(int k=1;k<=7;k++) {
   const float t=k/8.f;
   const float aa=side<2?minA+(maxA-minA)*t:(side==2?minA-offset:maxA+offset);
   const float bb=side>=2?minB+(maxB-minB)*t:(side==0?minB-offset:maxB+offset);
   const int x=std::lround(v.x+aa*ax+bb*bx),y=std::lround(v.y+aa*ay+bb*by);
   if(x<0||x>=w||y<0||y>=h)continue;
   const int i=(y*w+x)*4;const float l=(p[i]+p[i+1]+p[i+2])/3.f;
   samples++;if(l<light/n*.73f)dark++;
  }
  v.contrast=samples?float(dark)/samples:0;
  if(white&&v.contrast<.43f)continue;
  v.visible=true;found.push_back(v);
 }
 return found;
}
inline State Detect(const uint8_t* p,int w,int h,const State& previous={},const Patch* whiteOverride=nullptr) {
 State out=previous;out.patches={};
 if(!p||w<8||h<8)return out;
 const std::array<std::vector<Patch>,2> candidates={whiteOverride?(whiteOverride->visible?std::vector<Patch>{*whiteOverride}:std::vector<Patch>{}):Find(p,w,h,true),Find(p,w,h,false)};
 if(!previous.anchored) {
  float best=-1,second=-1;int left=-1,right=-1;
  for(size_t i=0;i<candidates[0].size();i++)for(size_t j=0;j<candidates[1].size();j++) {
   const auto& a=candidates[0][i];const auto& b=candidates[1][j];
   const float gap=std::hypot(a.x-b.x,a.y-b.y),sizeRatio=std::min(a.area,b.area)/std::max(a.area,b.area);
   if(gap<w*.09f||gap>w*.55f||sizeRatio<.2f)continue;
   const float score=a.contrast+sizeRatio*.5f+std::min(std::sqrt(a.area*b.area)/(w*h*.01f),1.f)*.5f-gap/w*.25f;
   if(score>best){second=best;best=score;left=i;right=j;}else second=std::max(second,score);
  }
  // Do not silently pick between two similarly plausible white objects.
  if(left<0||(second>=0&&best-second<.12f))return out;
  out.patches={candidates[0][left],candidates[1][right]};out.anchors=out.patches;out.anchored=true;
  out.spacing=std::hypot(out.patches[0].x-out.patches[1].x,out.patches[0].y-out.patches[1].y);
  out.axisX=(out.patches[1].x-out.patches[0].x)/out.spacing;
  out.axisY=(out.patches[1].y-out.patches[0].y)/out.spacing;
  return out;
 }
 for(int side=0;side<2;side++) {
  float best=1e9,second=1e9;int chosen=-1;
  const auto& anchor=previous.anchors[side];
  for(size_t k=0;k<candidates[side].size();k++) {
   const auto& v=candidates[side][k];const float scale=v.area/anchor.area;
   const float dx=v.x-anchor.x,dy=v.y-anchor.y;
   const float across=std::abs(dx*previous.axisX+dy*previous.axisY);
   if(scale<.4f||scale>2.5f||across>previous.spacing*.48f||std::hypot(dx,dy)>w*.5f)continue;
   const float score=across/previous.spacing+std::abs(std::log(scale))*.25f;
   if(score<best){second=best;best=score;chosen=k;}else second=std::min(second,score);
  }
  // Reject ambiguity, including a similarly sized object revealed by a hand.
  if(chosen>=0&&second-best>.18f)out.patches[side]=candidates[side][chosen];
 }
 return out;
}
}
