#include "../Source/UnrealDock/DockReference.h"
#include <fstream>
#include <cstdio>
#include <chrono>
#include <cassert>
using namespace DockMarkers;
std::vector<uint8_t> read(const char* path){std::vector<uint8_t> p(640*480*4);std::ifstream f(path,std::ios::binary);f.read((char*)p.data(),p.size());assert(f.gcount()==p.size());return p;}
int main(int argc,char**argv){assert(argc>1);auto a=read(argv[1]);auto r=LearnReference(a.data(),640,480,340,307);assert(!r.pixels.empty());
 auto hidden=a;for(int y=250;y<365;y++)for(int x=285;x<395;x++){int i=(y*640+x)*4;hidden[i]=105;hidden[i+1]=140;hidden[i+2]=175;}
 auto white=MatchReference(a.data(),640,480,r,{});auto anchored=Detect(a.data(),640,480,{},&white);assert(anchored.patches[0].visible&&anchored.patches[1].visible);float lostScore;auto lost=MatchReference(hidden.data(),640,480,r,anchored,&lostScore);printf("covered patch: visible %d score %.3f\n",lost.visible,lostScore);assert(!lost.visible);
 for(int i=1;i<argc;i++){auto b=read(argv[i]);float confidence;auto start=std::chrono::steady_clock::now();auto found=MatchReference(b.data(),640,480,r,{},&confidence);printf("%s visible %d x %.1f y %.1f score %.3f time %.3f\n",argv[i],found.visible,found.x,found.y,confidence,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());assert(found.visible);}
}
