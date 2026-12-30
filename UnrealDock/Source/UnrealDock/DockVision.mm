#include "DockVision.h"
#include "Apple/PreAppleSystemHeaders.h"
#define FVector AppleCarbonFVector
#import <Vision/Vision.h>
#import <CoreGraphics/CoreGraphics.h>
#undef FVector
#include "Apple/PostAppleSystemHeaders.h"
// Find the smooth molded grip surfaces even when their rounded ends do not
// form a rectangle. All operations are local CPU pixel analysis; no OpenCV.
static TArray<FDockHandle> SurfaceHandles(const TArray<uint8>& P,int W,int H,int MinimumRed=45,int TextureRange=54) {
 TArray<uint8> Mask,Temp;Mask.SetNumZeroed(W*H);Temp.SetNumZeroed(W*H);
 for(int y=2;y<H-2;y++)for(int x=2;x<W-2;x++){
  const int i=(y*W+x)*4;const int B=P[i],G=P[i+1],R=P[i+2];
  if(R<MinimumRed||R>150||R-G>28||G-B>32||R-G<-10||G-B<-10)continue;
  int Lo=765,Hi=0;for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
   const int j=((y+dy)*W+x+dx)*4,L=P[j]+P[j+1]+P[j+2];Lo=FMath::Min(Lo,L);Hi=FMath::Max(Hi,L);
  }
  if(Hi-Lo<TextureRange)Mask[y*W+x]=1;
 }
 // A small opening separates grip surfaces from screws and rough metal.
 for(int pass=0;pass<4;pass++){
  FMemory::Memzero(Temp.GetData(),Temp.Num());
  for(int y=1;y<H-1;y++)for(int x=1;x<W-1;x++){
   const int i=y*W+x;
   Temp[i]=pass<2?(Mask[i]&&Mask[i-1]&&Mask[i+1]&&Mask[i-W]&&Mask[i+W]):(Mask[i]||Mask[i-1]||Mask[i+1]||Mask[i-W]||Mask[i+W]);
  }
  Swap(Mask,Temp);
 }
 TArray<FDockHandle> Found;TArray<int> Region;
 for(int seed=0;seed<W*H;seed++)if(Mask[seed]){
  Region.Reset();Region.Add(seed);Mask[seed]=0;
  double SX=0,SY=0,SXX=0,SYY=0,SXY=0;
  for(int k=0;k<Region.Num();k++){
   const int i=Region[k],x=i%W,y=i/W;SX+=x;SY+=y;SXX+=x*x;SYY+=y*y;SXY+=x*y;
   const int Adj[4]={x>0?i-1:-1,x<W-1?i+1:-1,y>0?i-W:-1,y<H-1?i+W:-1};
   for(int j:Adj)if(j>=0&&Mask[j]){Mask[j]=0;Region.Add(j);}
  }
  const int N=Region.Num();if(N<W*H*.004)continue;
  const double CX=SX/N,CY=SY/N,XX=SXX/N-CX*CX,YY=SYY/N-CY*CY,XY=SXY/N-CX*CY;
  const double Angle=.5*FMath::Atan2(2*XY,XX-YY);FVector2D Axis(FMath::Cos(Angle),FMath::Sin(Angle)),Perp(-Axis.Y,Axis.X);
  double MinA=1e9,MaxA=-1e9,MinB=1e9,MaxB=-1e9;
  for(int i:Region){const FVector2D D(i%W-CX,i/W-CY);const double A=FVector2D::DotProduct(D,Axis),B=FVector2D::DotProduct(D,Perp);MinA=FMath::Min(MinA,A);MaxA=FMath::Max(MaxA,A);MinB=FMath::Min(MinB,B);MaxB=FMath::Max(MaxB,B);}
  const double Length=MaxA-MinA,Width=MaxB-MinB,Fill=N/FMath::Max(1.,Length*Width),Ratio=Length/FMath::Max(1.,Width);
  if(Ratio<1.8||Ratio>9||Length<W*.10||Length>W*.5||Fill<.7||CX<W*.12||CX>W*.88||CY<H*.04||CY>H*.96)continue;
  FDockHandle V;V.Center=FVector2D(CX,CY);V.Axis=Axis;V.Length=Length;V.Width=Width;V.Confidence=1.5f;
  V.Corners[0]=V.Center+Axis*MinA+Perp*MinB;V.Corners[1]=V.Center+Axis*MaxA+Perp*MinB;V.Corners[2]=V.Center+Axis*MaxA+Perp*MaxB;V.Corners[3]=V.Center+Axis*MinA+Perp*MaxB;
  Found.Add(V);
 }
 return Found;
}
FDockDetection DetectDockHandles(const TArray<uint8>& Pixels,int32 W,int32 H,const FDockDetection& Previous) {
 FDockDetection Out; Out.Message=TEXT("Looking for two throttle handles");
 @autoreleasepool {
  // The sequence tracker may retain its input image after this call. Give
  // CoreGraphics its own immutable backing store, independent of the preview.
  CGColorSpaceRef Space=CGColorSpaceCreateDeviceRGB();
  CFDataRef ImageData=CFDataCreate(kCFAllocatorDefault,Pixels.GetData(),Pixels.Num());
  CGDataProviderRef Provider=CGDataProviderCreateWithCFData(ImageData);
  CGImageRef Image=CGImageCreate(W,H,8,32,W*4,Space,kCGBitmapByteOrder32Little|kCGImageAlphaPremultipliedFirst,Provider,nullptr,false,kCGRenderingIntentDefault);
  CGDataProviderRelease(Provider);CFRelease(ImageData);
  if(!Image){CGColorSpaceRelease(Space);return Out;}
  Out.Message=TEXT("Looking for visible throttle grips");
  VNDetectRectanglesRequest* Request=[[VNDetectRectanglesRequest alloc] init];
  Request.minimumConfidence=.3;Request.minimumAspectRatio=.12;Request.maximumAspectRatio=.65;Request.minimumSize=.045;Request.maximumObservations=50;Request.quadratureTolerance=40;
  VNImageRequestHandler* Handler=[[VNImageRequestHandler alloc] initWithCGImage:Image options:@{}];
  NSError* Error=nil;[Handler performRequests:@[Request] error:&Error];
  TArray<FDockHandle> Candidates=SurfaceHandles(Pixels,W,H);Candidates.Append(SurfaceHandles(Pixels,W,H,20,27));
  if(!Error)for(VNRectangleObservation* R in Request.results){
   FDockHandle V;CGPoint Q[4]={R.topLeft,R.topRight,R.bottomRight,R.bottomLeft};
   for(int k=0;k<4;k++){V.Corners[k]=FVector2D(Q[k].x*W,(1-Q[k].y)*H);V.Center+=V.Corners[k]*.25;}
   const FVector2D A=V.Corners[1]-V.Corners[0],B=V.Corners[3]-V.Corners[0];
   V.Length=FMath::Max(A.Size(),B.Size());V.Width=FMath::Min(A.Size(),B.Size());V.Axis=(A.Size()>B.Size()?A:B).GetSafeNormal();if(V.Axis.X<0)V.Axis*=-1;
   float Ratio=V.Length/FMath::Max(1.f,V.Width);
   if(Ratio<2.1||Ratio>7.5||V.Length<W*.09||V.Length>W*.55||V.Center.X<W*.12||V.Center.X>W*.88||V.Center.Y<H*.04||V.Center.Y>H*.96)continue;
   float Mean=0,Red=0,Green=0,Blue=0;int N=0;
   for(float u=.2;u<.81;u+=.15)for(float v=.2;v<.81;v+=.15){FVector2D P=V.Corners[0]+A*u+B*v;int x=FMath::Clamp(FMath::RoundToInt(P.X),0,W-1),y=FMath::Clamp(FMath::RoundToInt(P.Y),0,H-1),i=(y*W+x)*4;Blue+=Pixels[i];Green+=Pixels[i+1];Red+=Pixels[i+2];N++;}
   Red/=N;Green/=N;Blue/=N;Mean=(Red+Green+Blue)/3;
   // Neutral/dark molded grips; exclude bright paper, skin, and yellow tools.
   if(Mean<25||Mean>175||FMath::Max3(Red,Green,Blue)-FMath::Min3(Red,Green,Blue)>65||Red>Green*1.6)continue;
   V.Confidence=R.confidence;Candidates.Add(V);
  }
  if(Previous.Valid){
   Out.HasAnchors=Previous.HasAnchors;for(int side=0;side<2;side++)Out.Anchors[side]=Previous.HasAnchors?Previous.Anchors[side]:Previous.Handles[side];
   TArray<float> Cost[2];for(int side=0;side<2;side++){
    for(const auto& V:Candidates){const auto& Old=Previous.Handles[side];
     const auto& Anchor=Out.Anchors[side];
     const float Distance=FVector2D::Distance(V.Center,Old.Center),Scale=V.Length/FMath::Max(1.f,Anchor.Length),Alignment=FMath::Abs(FVector2D::DotProduct(V.Axis,Anchor.Axis));
     // Each handle travels across its own lane, perpendicular to the grip.
     // The fixed lane lets us reacquire the same side after a hand is removed.
     const float Across=FMath::Abs(FVector2D::DotProduct(V.Center-Anchor.Center,Anchor.Axis));
     float Value=MAX_flt;
     if(Across<Anchor.Length*.38&&FVector2D::Distance(V.Center,Anchor.Center)<W*.5&&Scale>.65&&Scale<1.65&&Alignment>.8)
      Value=Distance/W*.4f+Across/W*3+FMath::Abs(FMath::Loge(Scale))*.15f+(1-Alignment)*.1f+(V.Confidence<1.4?.04f:0.f);
     Cost[side].Add(Value);
    }
   }
   float BestCost=MAX_flt;int IDs[2]={-1,-1};
   for(int i=0;i<Candidates.Num();i++)for(int j=0;j<Candidates.Num();j++)if(i!=j&&Cost[0][i]<MAX_flt&&Cost[1][j]<MAX_flt&&FVector2D::Distance(Candidates[i].Center,Candidates[j].Center)>W*.07){
    const float Sum=Cost[0][i]+Cost[1][j];if(Sum<BestCost){BestCost=Sum;IDs[0]=i;IDs[1]=j;}
   }
   if(IDs[0]>=0){Out.Valid=true;Out.Message=TEXT("Following left and right grips independently");}
   else {
    float Lowest=MAX_flt;int Side=-1,Index=-1;
    for(int side=0;side<2;side++)for(int k=0;k<Candidates.Num();k++)if(Cost[side][k]<Lowest){Lowest=Cost[side][k];Side=side;Index=k;}
    if(Side>=0)IDs[Side]=Index;
    Out.Message=TEXT("Grip hidden or unclear - tracking paused");
   }
   for(int side=0;side<2;side++)if(IDs[side]>=0){Out.Handles[side]=Candidates[IDs[side]];Out.Handles[side].Visible=true;}
   [Handler release];[Request release];CGImageRelease(Image);CGColorSpaceRelease(Space);return Out;
  }
  float Best=-1;int BI=-1,BJ=-1;
  for(int i=0;i<Candidates.Num();i++)for(int j=i+1;j<Candidates.Num();j++){
   const auto&A=Candidates[i];const auto&B=Candidates[j];const float Dot=FMath::Abs(FVector2D::DotProduct(A.Axis,B.Axis));if(Dot<(Previous.Valid?.75f:.9f))continue;
   const float Scale=FMath::Min(A.Length,B.Length)/FMath::Max(A.Length,B.Length),Gap=FVector2D::Distance(A.Center,B.Center),Length=(A.Length+B.Length)*.5;
   if(Scale<(Previous.Valid?.35f:.5f)||Gap<Length*.6||Gap>Length*(Previous.Valid?3.5f:2.3f))continue;
   const FVector2D D=(B.Center-A.Center).GetSafeNormal();const float Along=FMath::Abs(FVector2D::DotProduct(D,A.Axis));if(!Previous.Valid&&Along<.65)continue;
   const float MidDistance=(A.Center+B.Center-FVector2D(W,H)).Size()/(W+H);
   float Score=Dot*2+Scale+Along+FMath::Min(Length/W,.3f)*3-MidDistance+(A.Confidence+B.Confidence)*.5f;
   if(Previous.Valid){const float Same=FVector2D::Distance(A.Center,Previous.Handles[0].Center)+FVector2D::Distance(B.Center,Previous.Handles[1].Center),Swap=FVector2D::Distance(A.Center,Previous.Handles[1].Center)+FVector2D::Distance(B.Center,Previous.Handles[0].Center);Score-=FMath::Min(Same,Swap)/W*3;}
   if(Score>Best){Best=Score;BI=i;BJ=j;}
  }
  if(BI>=0){Out.Handles[0]=Candidates[BI];Out.Handles[1]=Candidates[BJ];if(Out.Handles[0].Center.X>Out.Handles[1].Center.X)Swap(Out.Handles[0],Out.Handles[1]);
   if(Previous.Valid){const float Same=FVector2D::Distance(Out.Handles[0].Center,Previous.Handles[0].Center)+FVector2D::Distance(Out.Handles[1].Center,Previous.Handles[1].Center),Swapped=FVector2D::Distance(Out.Handles[1].Center,Previous.Handles[0].Center)+FVector2D::Distance(Out.Handles[0].Center,Previous.Handles[1].Center);if(Swapped<Same)Swap(Out.Handles[0],Out.Handles[1]);}
   Out.Handles[0].Visible=true;Out.Handles[1].Visible=true;Out.HasAnchors=true;Out.Anchors[0]=Out.Handles[0];Out.Anchors[1]=Out.Handles[1];Out.Valid=true;Out.Score=FMath::Clamp((Best-2.f)/3.f,0.f,1.f);Out.Message=TEXT("Left and right handles found automatically");
   for(int i=0;i<2;i++)if(Previous.Valid&&FVector2D::Distance(Out.Handles[i].Center,Previous.Handles[i].Center)>W*.18){Out.Valid=false;Out.Message=TEXT("Large handle jump - reacquiring");}
  }

  [Handler release];[Request release];CGImageRelease(Image);CGColorSpaceRelease(Space);
 }
 return Out;
}
