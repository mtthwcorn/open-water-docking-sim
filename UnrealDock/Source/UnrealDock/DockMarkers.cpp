#include "DockVision.h"
#include "DockReference.h"
FDockDetection DetectDockMarkers(const TArray<uint8>& Pixels,int32 W,int32 H,const FDockDetection& Previous,const TSharedPtr<DockMarkers::Reference,ESPMode::ThreadSafe>& Reference){
 FDockDetection Out;
 if(Pixels.Num()!=W*H*4){Out.Message=TEXT("Waiting for a complete camera frame");return Out;}
 if(!Reference.IsValid()){Out.Message=TEXT("Choose the white patch once to learn its appearance");return Out;}
 DockMarkers::State Old;
 Old.anchored=Previous.HasAnchors;
 if(Old.anchored){
  const auto Delta=Previous.Anchors[1].Center-Previous.Anchors[0].Center;
  Old.spacing=Delta.Size();Old.axisX=Delta.X/Old.spacing;Old.axisY=Delta.Y/Old.spacing;
  for(int i=0;i<2;i++){Old.anchors[i].x=Previous.Anchors[i].Center.X;Old.anchors[i].y=Previous.Anchors[i].Center.Y;Old.anchors[i].area=Previous.Anchors[i].Area;}
 }
 DockMarkers::Patch White;
 if(Reference.IsValid())White=DockMarkers::MatchReference(Pixels.GetData(),W,H,*Reference,Old);
 const auto Found=DockMarkers::Detect(Pixels.GetData(),W,H,Old,Reference.IsValid()?&White:nullptr);
 auto Convert=[](const DockMarkers::Patch& P){FDockHandle H;H.Visible=P.visible;H.Center=FVector2D(P.x,P.y);H.Area=P.area;H.Length=P.length;H.Width=P.width;H.Confidence=P.visible?1:0;for(int k=0;k<4;k++)H.Corners[k]=FVector2D(P.corners[k*2],P.corners[k*2+1]);return H;};
 for(int i=0;i<2;i++){Out.Handles[i]=Convert(Found.patches[i]);Out.Anchors[i]=Convert(Found.anchors[i]);}
 Out.HasAnchors=Found.anchored;Out.Valid=Out.Handles[0].Visible&&Out.Handles[1].Visible;
 Out.Message=Out.Valid?TEXT("Following WHITE left and BLUE right patches"):
  !Found.anchored?TEXT("Show both patches clearly: WHITE left, BLUE right"):
  !Out.Handles[0].Visible?TEXT("White patch hidden or unclear - practice paused"):TEXT("Blue patch hidden or unclear - practice paused");
 if(!Reference.IsValid())Out.Message=TEXT("Choose the white patch once to learn its appearance");
 return Out;
}
