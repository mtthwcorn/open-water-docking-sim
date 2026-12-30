#pragma once
#include "DockMarkerCore.h"
namespace DockMarkers {
struct Reference {
 std::vector<float> pixels;
 int size=24;
 float x=0,y=0,score=0;
};
inline std::vector<float> Gray(const uint8_t* p,int w,int h){
 std::vector<float> g((w/4)*(h/4));
 for(int y=0;y<h/4;y++)for(int x=0;x<w/4;x++){
  float v=0;for(int yy=0;yy<4;yy++)for(int xx=0;xx<4;xx++){int i=((y*4+yy)*w+x*4+xx)*4;v+=(p[i]+p[i+1]*2+p[i+2])*.25f;}
  g[y*(w/4)+x]=v/16;
 }
 return g;
}
inline Reference LearnReference(const uint8_t* p,int w,int h,float x,float y){
 Reference r;r.x=x;r.y=y;auto g=Gray(p,w,h);int cx=std::lround(x/4),cy=std::lround(y/4);
 if(cx<r.size/2||cy<r.size/2||cx+r.size/2>=w/4||cy+r.size/2>=h/4)return r;
 float mean=0;for(int yy=0;yy<r.size;yy++)for(int xx=0;xx<r.size;xx++){float v=g[(cy-r.size/2+yy)*(w/4)+cx-r.size/2+xx];r.pixels.push_back(v);mean+=v;}
 mean/=r.pixels.size();float variance=0;for(float& v:r.pixels){v-=mean;variance+=v*v;}
 if(variance<r.pixels.size()*100){r.pixels.clear();return r;}
 for(float& v:r.pixels)v/=std::sqrt(variance);
 return r;
}
inline Patch MatchReference(const uint8_t* p,int w,int h,const Reference& r,const State& previous,float* confidence=nullptr){
 Patch out;if(r.pixels.empty())return out;const auto g=Gray(p,w,h);const int gw=w/4,gh=h/4;
 struct Hit{float score,x,y,scale;};std::vector<Hit> hits;
 Hit best{-1,0,0,1};
 for(float scale:{.7f,.85f,1.f,1.15f,1.3f}){
  const int extent=std::ceil(r.size*.5f*scale)+1;
  for(int cy=extent;cy<gh-extent;cy++)for(int cx=extent;cx<gw-extent;cx++){
   if(previous.anchored){float dx=cx*4-previous.anchors[0].x,dy=cy*4-previous.anchors[0].y;
    if(std::abs(dx*previous.axisX+dy*previous.axisY)>previous.spacing*.48f||std::hypot(dx,dy)>w*.5f)continue;}
   const int pi=((cy*4)*w+cx*4)*4;
   if((p[pi]+p[pi+1]+p[pi+2])/3.f<95)continue;
   float sum=0,square=0,dot=0;
   for(int y=0;y<r.size;y++)for(int x=0;x<r.size;x++){
    const int xx=std::lround(cx+(x-r.size/2)*scale),yy=std::lround(cy+(y-r.size/2)*scale);
    const float v=g[yy*gw+xx];sum+=v;square+=v*v;dot+=r.pixels[y*r.size+x]*v;
   }
   const float variance=square-sum*sum/r.pixels.size();
   if(variance<r.pixels.size()*70)continue;
   const float score=dot/std::sqrt(variance);
   if(score>.5f){Hit hit{score,float(cx*4),float(cy*4),scale};hits.push_back(hit);if(score>best.score)best=hit;}
  }
 }
 if(confidence)*confidence=best.score;
 if(best.score<.74f)return out;
 float second=-1;for(const auto& hit:hits)if(std::hypot(hit.x-best.x,hit.y-best.y)>r.size*2.f)second=std::max(second,hit.score);
 if(best.score-second<.09f)return out;
 out.visible=true;out.x=best.x;out.y=best.y;out.length=out.width=r.size*4*best.scale;out.area=out.length*out.width;
 const float half=out.length*.5f;
 out.corners={out.x-half,out.y-half,out.x+half,out.y-half,out.x+half,out.y+half,out.x-half,out.y+half};
 return out;
}
}
