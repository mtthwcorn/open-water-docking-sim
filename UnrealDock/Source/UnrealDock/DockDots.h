#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Reflective circular stickers with a dark rim, in a row of three per grip.
// No color identity assumptions: each handle is explicitly selected once.
namespace DockDots {
struct Dot { float x=0,y=0,area=0,radius=0,contrast=0; };
struct Pattern {
 bool visible=false;
 float x=0,y=0,area=0,length=0,width=0,ax=1,ay=0,quality=0;
 std::array<Dot,3> dots{};
};
inline std::vector<Dot> FindDots(const uint8_t* p,int w,int h) {
 std::vector<Dot> dots;
 if(!p||w<16||h<16)return dots;
 const float scale=w/640.f;
 std::vector<uint8_t> mask(w*h);
 std::vector<int> region;
 for(int threshold : {110,140,170}) {
  for(int i=0;i<w*h;i++) {
   const int b=p[4*i],g=p[4*i+1],r=p[4*i+2];
   mask[i]=(r+g+b)>threshold*3 && std::max({r,g,b})-std::min({r,g,b})<90;
  }
  for(int seed=0;seed<w*h;seed++)if(mask[seed]) {
   region.clear();region.push_back(seed);mask[seed]=0;
   double sx=0,sy=0,light=0;int x0=w,x1=0,y0=h,y1=0;
   for(size_t k=0;k<region.size();k++) {
    const int i=region[k],x=i%w,y=i/w;
    sx+=x;sy+=y;light+=(p[4*i]+p[4*i+1]+p[4*i+2])/3.f;
    x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);
    const int adjacent[4]={x>0?i-1:-1,x<w-1?i+1:-1,y>0?i-w:-1,y<h-1?i+w:-1};
    for(int j:adjacent)if(j>=0&&mask[j]){mask[j]=0;region.push_back(j);}
   }
   const float n=region.size(),bw=x1-x0+1,bh=y1-y0+1;
   if(n<6*scale*scale||n>160*scale*scale||x0<2||y0<2||x1>w-3||y1>h-3||std::max(bw,bh)>std::min(bw,bh)*2.4f||n/(bw*bh)<.53f)continue;
   Dot d;d.x=sx/n;d.y=sy/n;d.area=n;d.radius=std::sqrt(n/3.14159265f);
   float ring=0;int dark=0,count=0;
   for(int k=0;k<24;k++) {
    const float angle=k*6.2831853f/24;
    const int x=std::lround(d.x+std::cos(angle)*(bw*.5f+std::max(1.3f,scale))),y=std::lround(d.y+std::sin(angle)*(bh*.5f+std::max(1.3f,scale)));
    if(x<0||x>=w||y<0||y>=h)continue;
    const int i=(y*w+x)*4;const float v=(p[i]+p[i+1]+p[i+2])/3.f;
    ring+=v;count++;if(v<light/n-22)dark++;
   }
   if(count<20||dark<count*.7f)continue;
   d.contrast=light/n-ring/count;if(d.contrast<28)continue;
   bool merged=false;
   for(auto& old:dots)if(std::hypot(d.x-old.x,d.y-old.y)<std::max(d.radius,old.radius)) {
    if(d.contrast>old.contrast)old=d;
    merged=true;break;
   }
   if(!merged)dots.push_back(d);
  }
 }
 std::sort(dots.begin(),dots.end(),[](const Dot&a,const Dot&b){return a.contrast>b.contrast;});
 if(dots.size()>160)dots.resize(160);
 return dots;
}
inline std::vector<Pattern> FindPatterns(const uint8_t* p,int w,int h) {
 const auto dots=FindDots(p,w,h);std::vector<Pattern> patterns;
 for(size_t m=0;m<dots.size();m++)for(size_t a=0;a<dots.size();a++)if(a!=m)for(size_t b=a+1;b<dots.size();b++)if(b!=m) {
  const auto& A=dots[a];const auto& M=dots[m];const auto& B=dots[b];
  const float ux=A.x-M.x,uy=A.y-M.y,vx=B.x-M.x,vy=B.y-M.y;
  const float da=std::hypot(ux,uy),db=std::hypot(vx,vy),radius=(A.radius+M.radius+B.radius)/3;
  if(da<radius*4.5f||db<radius*4.5f||da>radius*20||db>radius*20||da/db<.68f||da/db>1.47f)continue;
  const float bend=std::abs(ux*vy-uy*vx)/(da*db);
  if(ux*vx+uy*vy>0||bend>.45f)continue;
  if(std::min({A.area,M.area,B.area})/std::max({A.area,M.area,B.area})<.45f)continue;
  bool skipped=false;
  for(size_t k=0;k<dots.size()&&!skipped;k++)if(k!=a&&k!=b&&k!=m){
   const auto& D=dots[k];if(D.area<std::min({A.area,M.area,B.area})*.5f||D.area>std::max({A.area,M.area,B.area})*2)continue;
   for(const auto& E:{A,B}){
    const float ex=E.x-M.x,ey=E.y-M.y,t=((D.x-M.x)*ex+(D.y-M.y)*ey)/(ex*ex+ey*ey);
    if(t>.18f&&t<.82f&&std::hypot(D.x-M.x-t*ex,D.y-M.y-t*ey)<radius*1.6f)skipped=true;
   }
  }
  if(skipped)continue;
  Pattern q;q.visible=true;q.x=M.x;q.y=M.y;q.area=A.area+M.area+B.area;q.length=std::hypot(B.x-A.x,B.y-A.y);q.width=radius*2;
  q.ax=(B.x-A.x)/q.length;q.ay=(B.y-A.y)/q.length;q.dots={A,M,B};
  q.quality=std::min({A.contrast,M.contrast,B.contrast})/255.f-bend*.25f-std::abs(std::log(da/db))*.1f;
  patterns.push_back(q);
 }
 return patterns;
}
inline Pattern Select(const std::vector<Pattern>& patterns,float x,float y,int w) {
 Pattern out;float best=w*.06f;
 for(const auto& p:patterns){const float d=std::hypot(p.x-x,p.y-y);if(d<best){best=d;out=p;}}
 return out;
}
inline float MatchCost(const Pattern& p,const Pattern& anchor,const Pattern& previous,const Pattern& otherAnchor,int w) {
 if(!anchor.visible||!otherAnchor.visible)return 1e9f;
 const float gap=std::hypot(otherAnchor.x-anchor.x,otherAnchor.y-anchor.y);
 if(gap<w*.025f||anchor.length<=0||anchor.area<=0)return 1e9f;
 const float crossX=(otherAnchor.x-anchor.x)/gap,crossY=(otherAnchor.y-anchor.y)/gap;
 const float dx=p.x-anchor.x,dy=p.y-anchor.y,across=std::abs(dx*crossX+dy*crossY);
 const float length=p.length/anchor.length,area=p.area/anchor.area;
 if(!p.visible||across>gap*.42f||std::hypot(dx,dy)>w*.55f||length<.30f||length>1.6f||area<.15f||area>3.5f)return 1e9f;
 if(std::abs(p.ax*anchor.ax+p.ay*anchor.ay)<.68f)return 1e9f;
 const float distance=previous.visible?std::hypot(p.x-previous.x,p.y-previous.y)/w:0;
 return across/gap+std::abs(std::log(length))*.16f+std::abs(std::log(area))*.07f+distance*.7f-p.quality*.15f;
}
inline bool SharesDot(const Pattern& a,const Pattern& b) {
 for(const auto& x:a.dots)for(const auto& y:b.dots)if(std::hypot(x.x-y.x,x.y-y.y)<std::max(x.radius,y.radius))return true;
 return false;
}
// A tilted grip exposes rows on its two adjacent faces. Their centers are
// displaced across the row, not along it. Never merge overlapping triplets:
// those may bridge stickers belonging to different handles.
inline bool AdjacentFaces(const Pattern& a,const Pattern& b) {
 if(!a.visible||!b.visible||a.length<=0||b.length<=0||SharesDot(a,b))return false;
 const float length=std::min(a.length,b.length),dx=b.x-a.x,dy=b.y-a.y;
 const float along=std::max(std::abs(dx*a.ax+dy*a.ay),std::abs(dx*b.ax+dy*b.ay));
 const float apart=std::hypot(dx,dy);
 return std::abs(a.ax*b.ax+a.ay*b.ay)>.95f&&along<length*.25f&&apart>std::max(a.width,b.width)*2&&apart<length*.8f
  &&std::max(a.length,b.length)<length*1.8f&&std::max(a.area,b.area)<std::min(a.area,b.area)*2;
}
inline Pattern Follow(const std::vector<Pattern>& patterns,const Pattern& anchor,const Pattern& previous,const Pattern& otherAnchor,int w) {
 Pattern out;float best=1e9f;
 for(const auto& p:patterns){const float score=MatchCost(p,anchor,previous,otherAnchor,w);if(score<best){best=score;out=p;}}
 for(const auto& p:patterns)if(std::hypot(p.x-out.x,p.y-out.y)>.1f&&!AdjacentFaces(p,out)&&MatchCost(p,anchor,previous,otherAnchor,w)-best<.10f){out.visible=false;break;}
 return out;
}
// Assign both handles together. The same physical sticker cannot belong to both.
inline std::array<Pattern,2> FollowPair(const std::vector<Pattern>& patterns,const std::array<Pattern,2>& anchors,const std::array<Pattern,2>& previous,int w) {
 std::array<Pattern,2> out{};float best=1e9f;
 struct Pair { std::array<Pattern,2> handles;float score; };
 std::vector<Pair> candidates;
 for(const auto& a:patterns){const float ca=MatchCost(a,anchors[0],previous[0],anchors[1],w);if(ca>=1e8f)continue;
  for(const auto& b:patterns){const float cb=MatchCost(b,anchors[1],previous[1],anchors[0],w);if(cb>=1e8f||SharesDot(a,b))continue;
   const float score=ca+cb;candidates.push_back({{a,b},score});if(score<best){best=score;out={a,b};}
  }
 }
 if(best<1e8f){
  for(const auto& candidate:candidates)if(candidate.score-best<.10f){
   bool sameGrips=true;
   for(int s=0;s<2;s++)sameGrips&=std::hypot(candidate.handles[s].x-out[s].x,candidate.handles[s].y-out[s].y)<.1f||AdjacentFaces(candidate.handles[s],out[s]);
   if(!sameGrips){out[0].visible=false;out[1].visible=false;return out;}
  }
  return out;
 }
 out[0]=Follow(patterns,anchors[0],previous[0],anchors[1],w);out[1]=Follow(patterns,anchors[1],previous[1],anchors[0],w);
 if(out[0].visible&&out[1].visible&&SharesDot(out[0],out[1])){
  const float a=MatchCost(out[0],anchors[0],previous[0],anchors[1],w),b=MatchCost(out[1],anchors[1],previous[1],anchors[0],w);
  if(std::abs(a-b)<.10f){out[0].visible=false;out[1].visible=false;return out;}
  out[a<b?1:0].visible=false;
 }
 // If one grip is clear, reserve its dots before reacquiring the other grip.
 if(out[0].visible!=out[1].visible){
  const int good=out[0].visible?0:1,missing=1-good;std::vector<Pattern> remaining;
  for(const auto& p:patterns)if(!SharesDot(p,out[good]))remaining.push_back(p);
  out[missing]=Follow(remaining,anchors[missing],previous[missing],anchors[good],w);
 }
 return out;
}
}
