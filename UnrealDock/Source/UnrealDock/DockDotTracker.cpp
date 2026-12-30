#include "DockVision.h"
#include "DockDots.h"
static FDockHandle ToHandle(const DockDots::Pattern& P){
 FDockHandle H;H.Visible=P.visible;H.Center=FVector2D(P.x,P.y);H.Axis=FVector2D(P.ax,P.ay);H.Area=P.area;H.Length=P.length;H.Width=P.width;H.Confidence=P.quality;
 const FVector2D Along=H.Axis*(P.length+P.width)*.5,Across=FVector2D(-P.ay,P.ax)*P.width;
 H.Corners[0]=H.Center-Along-Across;H.Corners[1]=H.Center+Along-Across;H.Corners[2]=H.Center+Along+Across;H.Corners[3]=H.Center-Along+Across;
 for(int k=0;k<3;k++)H.Dots[k]=FVector2D(P.dots[k].x,P.dots[k].y);
 return H;
}
static DockDots::Pattern ToPattern(const FDockHandle& H){
 DockDots::Pattern P;P.visible=H.Visible;P.x=H.Center.X;P.y=H.Center.Y;P.ax=H.Axis.X;P.ay=H.Axis.Y;P.length=H.Length;P.width=H.Width;P.area=H.Area;P.quality=H.Confidence;return P;
}
FDockHandle SelectDockDots(const TArray<uint8>& Pixels,int32 W,int32 H,FVector2D Point){
 if(Pixels.Num()!=W*H*4)return FDockHandle();
 return ToHandle(DockDots::Select(DockDots::FindPatterns(Pixels.GetData(),W,H),Point.X,Point.Y,W));
}
FDockDetection DetectDockDots(const TArray<uint8>& Pixels,int32 W,int32 H,const FDockDetection& Previous){
 FDockDetection Out;for(int s=0;s<2;s++)Out.Anchors[s]=Previous.Anchors[s];
 Out.HasAnchors=Out.Anchors[0].Visible&&Out.Anchors[1].Visible;
 if(!Out.HasAnchors){Out.Message=TEXT("Select LEFT dots, then RIGHT dots, with both in neutral");return Out;}
 if(Pixels.Num()!=W*H*4){Out.Message=TEXT("Waiting for a complete camera frame");return Out;}
 const auto Patterns=DockDots::FindPatterns(Pixels.GetData(),W,H);
 const auto Found=DockDots::FollowPair(Patterns,{ToPattern(Out.Anchors[0]),ToPattern(Out.Anchors[1])},{ToPattern(Previous.Handles[0]),ToPattern(Previous.Handles[1])},W);
 for(int s=0;s<2;s++)Out.Handles[s]=ToHandle(Found[s]);
 if(Out.Handles[0].Visible&&Out.Handles[1].Visible&&FVector2D::Distance(Out.Handles[0].Center,Out.Handles[1].Center)<W*.025){Out.Handles[0].Visible=false;Out.Handles[1].Visible=false;}
 Out.Valid=Out.Handles[0].Visible&&Out.Handles[1].Visible;
 Out.Message=Out.Valid?TEXT("Following both three-dot patterns"):
  !Out.Handles[0].Visible?TEXT("LEFT dots hidden or unclear - practice paused"):TEXT("RIGHT dots hidden or unclear - practice paused");
 return Out;
}
