#include "OpenWaterGame.h"
#include "ThrottleDetents.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SLeafWidget.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionTime.h"
#include "Components/TextRenderComponent.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

// Handle the pointer event itself. AHUD hit boxes query the primary user's cached
// cursor, which can be stale for remote/secondary pointers on macOS.
class SHelmControls : public SLeafWidget {
public:
 SLATE_BEGIN_ARGS(SHelmControls){} SLATE_END_ARGS()
 void Construct(const FArguments&){}
 struct Button {FName Name;FVector2D Position,Size;};
 TArray<Button> Buttons;
 FVector2D CanvasSize=FVector2D(1,1);
 TWeakObjectPtr<AOpenWaterGame> Game;
 FName Pressed;
 virtual FVector2D ComputeDesiredSize(float) const override{return FVector2D::ZeroVector;}
 virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32 Layer,const FWidgetStyle&,bool) const override{return Layer;}
 FName ButtonAt(const FGeometry& Geometry,const FPointerEvent& Event)const{
  const auto Size=Geometry.GetLocalSize();if(Size.X<=0||Size.Y<=0)return NAME_None;
  const auto Local=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
  const FVector2D P(Local.X*CanvasSize.X/Size.X,Local.Y*CanvasSize.Y/Size.Y);
  for(const auto& B:Buttons)if(P.X>=B.Position.X&&P.Y>=B.Position.Y&&P.X<B.Position.X+B.Size.X&&P.Y<B.Position.Y+B.Size.Y)return B.Name;
  return NAME_None;
 }
 virtual FReply OnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event)override{
  if(Event.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
  Pressed=ButtonAt(Geometry,Event);return Pressed.IsNone()?FReply::Unhandled():FReply::Handled().CaptureMouse(AsShared());
 }
 virtual FReply OnMouseButtonUp(const FGeometry& Geometry,const FPointerEvent& Event)override{
  if(Event.GetEffectingButton()!=EKeys::LeftMouseButton||Pressed.IsNone())return FReply::Unhandled();
  const FName Selected=Pressed;Pressed=NAME_None;
  if(ButtonAt(Geometry,Event)==Selected&&Game.IsValid())Game->Action(Selected);
  return FReply::Handled().ReleaseMouseCapture();
 }
 virtual void OnMouseCaptureLost(const FCaptureLostEvent&)override{Pressed=NAME_None;}
};

namespace {
UProceduralMeshComponent* Component(AActor* Owner,UMaterialInterface* Material){
 // Keep the actor origin fixed. Making the first positioned mesh the root
 // would add its position again to every subsequent piece (notably the dock).
 if(!Owner->GetRootComponent()){auto* Root=NewObject<USceneComponent>(Owner);Owner->AddInstanceComponent(Root);Owner->SetRootComponent(Root);Root->RegisterComponent();}
 auto* M=NewObject<UProceduralMeshComponent>(Owner);Owner->AddInstanceComponent(M);
 M->SetupAttachment(Owner->GetRootComponent());
 M->RegisterComponent();M->SetCollisionEnabled(ECollisionEnabled::NoCollision);M->SetMaterial(0,Material);return M;
}
void BuildMesh(UProceduralMeshComponent* M,const TArray<FVector>& V,const TArray<int32>& T,FLinearColor Color){
 TArray<FVector> Flat,Normals;TArray<int32> Tri;TArray<FLinearColor> Colors;TArray<FVector2D> UV;
 for(int i=0;i<T.Num();i+=3){const FVector A=V[T[i]],B=V[T[i+1]],C=V[T[i+2]],N=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
  const int K=Flat.Num();Flat.Append({A,B,C});Normals.Append({N,N,N});Tri.Append({K,K+1,K+2});Colors.Append({Color,Color,Color});UV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(0,1)});}
 M->CreateMeshSection_LinearColor(0,Flat,Tri,Normals,UV,Colors,TArray<FProcMeshTangent>(),false);
}
UProceduralMeshComponent* Block(AActor* Owner,UMaterialInterface* Mat,FVector P,FVector Size,FLinearColor Color){
 auto* M=Component(Owner,Mat);M->SetRelativeLocation(P);
 TArray<FVector> V={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};for(auto& X:V)X*=Size*.5;
 BuildMesh(M,V,{0,2,1,0,3,2,4,5,6,4,6,7,0,1,5,0,5,4,1,2,6,1,6,5,2,3,7,2,7,6,3,0,4,3,4,7},Color);return M;
}
void Rod(AActor* Owner,UMaterialInterface* Mat,FVector A,FVector B,float Radius,FLinearColor Color){
 auto* M=Component(Owner,Mat);const FVector D=(B-A).GetSafeNormal();const FVector U=FVector::CrossProduct(D,FMath::Abs(D.Z)>.9?FVector::RightVector:FVector::UpVector).GetSafeNormal()*Radius;const FVector V=FVector::CrossProduct(D,U);
 TArray<FVector> Points;TArray<int32> T;
 for(int i=0;i<12;i++){const float Q=i*2*PI/12;const FVector P=U*FMath::Cos(Q)+V*FMath::Sin(Q);Points.Add(A+P);Points.Add(B+P);}
 for(int i=0;i<12;i++){const int a=2*i,b=2*((i+1)%12);T.Append({a,b,b+1,a,b+1,a+1});}BuildMesh(M,Points,T,Color);
}
float Wave(float X,float Y,float T){return 4*FMath::Sin(X*.0041+Y*.0017+T*.72)+2*FMath::Sin(X*.007-Y*.004+T*1.13)+.8*FMath::Sin(X*.019+Y*.013+T*1.6);}
UMaterial* Surface(UObject* Owner,float Roughness,float Metallic=0){
 auto* M=NewObject<UMaterial>(Owner);M->SetShadingModel(MSM_DefaultLit);M->TwoSided=true;
#if WITH_EDITOR
 auto* C=NewObject<UMaterialExpressionVertexColor>(M);M->GetExpressionCollection().AddExpression(C);M->GetEditorOnlyData()->BaseColor.Expression=C;
 auto Scalar=[&](float V){auto* E=NewObject<UMaterialExpressionConstant>(M);E->R=V;M->GetExpressionCollection().AddExpression(E);return E;};
 M->GetEditorOnlyData()->Roughness.Expression=Scalar(Roughness);M->GetEditorOnlyData()->Metallic.Expression=Scalar(Metallic);
 M->PostEditChange();
#endif
 return M;
}
UMaterial* OceanSurface(UObject* Owner){
 auto* M=NewObject<UMaterial>(Owner);M->SetShadingModel(MSM_DefaultLit);M->TwoSided=true;M->bTangentSpaceNormal=false;
#if WITH_EDITOR
 auto Scalar=[&](float V){auto* E=NewObject<UMaterialExpressionConstant>(M);E->R=V;M->GetExpressionCollection().AddExpression(E);return E;};
 auto* Color=NewObject<UMaterialExpressionConstant3Vector>(M);Color->Constant=FLinearColor(.008,.055,.075);M->GetExpressionCollection().AddExpression(Color);
 M->GetEditorOnlyData()->BaseColor.Expression=Color;M->GetEditorOnlyData()->Roughness.Expression=Scalar(.24f);M->GetEditorOnlyData()->Specular.Expression=Scalar(.5f);
 auto* Position=NewObject<UMaterialExpressionWorldPosition>(M);M->GetExpressionCollection().AddExpression(Position);
 auto* Time=NewObject<UMaterialExpressionTime>(M);M->GetExpressionCollection().AddExpression(Time);
 auto* N=NewObject<UMaterialExpressionCustom>(M);N->OutputType=CMOT_Float3;N->Description=TEXT("Small moving surface ripples");
 FCustomInput P;P.InputName=TEXT("P");P.Input.Expression=Position;FCustomInput T;T.InputName=TEXT("T");T.Input.Expression=Time;N->Inputs={P,T};
 N->Code=TEXT("float d=max(length(ddx(P.xy)),length(ddy(P.xy))); float fine=exp(-d*.15); float swell=exp(-d*.012); float x=.065*cos(P.x*.012+P.y*.008+T*.65)*swell+.035*cos(P.x*.075-P.y*.035-T*1.3)*fine; float y=.055*cos(P.y*.014-P.x*.009+T*.75)*swell+.03*cos(P.y*.068+P.x*.042+T*1.1)*fine; return normalize(float3(x,y,1));");
 M->GetExpressionCollection().AddExpression(N);M->GetEditorOnlyData()->Normal.Expression=N;M->PostEditChange();
#endif
 return M;
}
UMaterial* WindshieldSurface(UObject* Owner){
 auto* M=Surface(Owner,.08f);M->BlendMode=BLEND_Translucent;M->TranslucencyLightingMode=TLM_Surface;
#if WITH_EDITOR
 auto* Opacity=NewObject<UMaterialExpressionConstant>(M);Opacity->R=.06f;M->GetExpressionCollection().AddExpression(Opacity);M->GetEditorOnlyData()->Opacity.Expression=Opacity;M->PostEditChange();
#endif
 return M;
}
UMaterial* TimberSurface(UObject* Owner){
 auto* M=Surface(Owner,.85f);
#if WITH_EDITOR
 auto* P=NewObject<UMaterialExpressionWorldPosition>(M);M->GetExpressionCollection().AddExpression(P);
 auto* C=NewObject<UMaterialExpressionVertexColor>(M);M->GetExpressionCollection().AddExpression(C);
 auto* Grain=NewObject<UMaterialExpressionCustom>(M);Grain->OutputType=CMOT_Float3;
 FCustomInput IP;IP.InputName=TEXT("P");IP.Input.Expression=P;FCustomInput IC;IC.InputName=TEXT("C");IC.Input.Expression=C;Grain->Inputs={IP,IC};
 Grain->Code=TEXT("float g=.86+.08*sin(P.x*2.3+sin(P.y*.042)*1.8)+.035*sin(P.x*12+P.y*.15); return C.rgb*g;");M->GetExpressionCollection().AddExpression(Grain);M->GetEditorOnlyData()->BaseColor.Expression=Grain;M->PostEditChange();
#endif
 return M;
}
// Rounded rectangular sections form outboard cowlings and molded fiberglass caps.
UProceduralMeshComponent* Molded(AActor* Owner,UMaterialInterface* Mat,FVector Position,FVector Size,FLinearColor Color){
 auto* M=Component(Owner,Mat);M->SetRelativeLocation(Position);TArray<FVector> V;TArray<int32> Indices;
 const float Heights[]={-.5f,-.44f,.22f,.43f,.5f},Scales[]={.72f,.94f,1.f,.87f,.58f};constexpr int Count=32;
 for(int R=0;R<5;R++)for(int I=0;I<Count;I++){const float A=2*PI*I/Count,C=FMath::Cos(A),S=FMath::Sin(A);V.Add(FVector(FMath::Sign(C)*FMath::Pow(FMath::Abs(C),.45f)*Size.X*.5*Scales[R],FMath::Sign(S)*FMath::Pow(FMath::Abs(S),.45f)*Size.Y*.5*Scales[R],Heights[R]*Size.Z));}
 for(int R=0;R<4;R++)for(int I=0;I<Count;I++){const int A=R*Count+I,B=R*Count+(I+1)%Count;Indices.Append({A,B,B+Count,A,B+Count,A+Count});}
 for(int I=1;I<Count-1;I++){Indices.Append({0,I+1,I,4*Count,4*Count+I,4*Count+I+1});}BuildMesh(M,V,Indices,Color);return M;
}
void Label(AActor* Owner,USceneComponent* Parent,FString Text,FVector Location,FRotator Rotation,float Size,FColor Color){
 auto* L=NewObject<UTextRenderComponent>(Owner);Owner->AddInstanceComponent(L);L->SetupAttachment(Parent?Parent:Owner->GetRootComponent());L->SetRelativeLocation(Location);L->SetRelativeRotation(Rotation);L->SetText(FText::FromString(Text));L->SetWorldSize(Size);L->SetHorizontalAlignment(EHTA_Center);L->SetTextRenderColor(Color);L->RegisterComponent();
}
}

AOpenWaterGame::AOpenWaterGame(){PrimaryActorTick.bCanEverTick=true;DefaultPawnClass=nullptr;HUDClass=AOpenWaterHUD::StaticClass();}
void AOpenWaterGame::BeginPlay(){
 Super::BeginPlay();Physics.SlipEnabled=true;Physics.Reset();CreateScene();CreateDock();
 if(LoadCalibration()&&Calibrated)Message=TEXT("Calibration restored. Confirm BOTH handles are neutral, then Space to start. N if sensors moved.");
 else ShowCalibrationStep();
}

void AOpenWaterGame::CreateScene(){
 HullMaterial=Surface(this,.32f);WaterMaterial=OceanSurface(this);
 auto* Paint=Surface(this,.18f,.12f);auto* Metal=Surface(this,.2f,.8f);auto* Glass=Surface(this,.075f,.35f);auto* Windshield=WindshieldSurface(this);
 auto* Sun=GetWorld()->SpawnActor<ADirectionalLight>();Sun->SetActorRotation(FRotator(-38,-55,0));
 auto* SunLight=Cast<UDirectionalLightComponent>(Sun->GetLightComponent());SunLight->SetMobility(EComponentMobility::Movable);SunLight->SetIntensity(80000.0);SunLight->SetLightColor(FLinearColor(1,.91,.78));SunLight->SetAtmosphereSunLight(true);
 GetWorld()->SpawnActor<ASkyAtmosphere>();
 auto* Sky=GetWorld()->SpawnActor<ASkyLight>();Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);Sky->GetLightComponent()->SetIntensity(1.7);Sky->GetLightComponent()->SetRealTimeCapture(true);
 auto* Fog=GetWorld()->SpawnActor<AExponentialHeightFog>();Fog->GetComponent()->SetFogDensity(.00025);Fog->GetComponent()->SetFogInscatteringColor(FLinearColor(.57,.68,.75));Fog->GetComponent()->SetStartDistance(50000);
 auto* Horizon=GetWorld()->SpawnActor<AActor>();Block(Horizon,HullMaterial,FVector(0,0,-5000),FVector(4000000,4000000,100),FLinearColor(.008,.09,.12));
 auto* Ocean=GetWorld()->SpawnActor<AActor>();Sea=Component(Ocean,WaterMaterial);
 TArray<int32> Indices;const int N=121;
 auto OceanCoord=[](int Index){float A=Index-60,Abs=FMath::Abs(A);return FMath::Sign(A)*(Abs<=46?Abs*200:9200+FMath::Pow((Abs-46)/14,3)*2000000);};
 for(int y=0;y<N;y++)for(int x=0;x<N;x++){SeaVertices.Add(FVector(OceanCoord(x),OceanCoord(y),0));SeaNormals.Add(FVector::UpVector);SeaUV.Add(FVector2D(x/12.f,y/12.f));SeaColors.Add(FLinearColor(.018,.22,.27));if(x<N-1&&y<N-1){int i=y*N+x;Indices.Append({i,i+1,i+N+1,i,i+N+1,i+N});}}
 Sea->CreateMeshSection_LinearColor(0,SeaVertices,Indices,SeaNormals,SeaUV,SeaColors,TArray<FProcMeshTangent>(),false);
 Boat=GetWorld()->SpawnActor<AActor>();auto* Hull=Component(Boat,HullMaterial);
 // Sailfish 282 proportions: 28 ft centerline, 9 ft 6 in beam; simplified walkaround geometry.
 TArray<FVector2D> Rim;for(const auto& P:DockPhysics::Hull(Physics.P))Rim.Add(FVector2D(P.X*100,P.Y*100));
 TArray<FVector> HullV;for(const auto& P:Rim)HullV.Add(FVector(P.X,P.Y,110));for(const auto& P:Rim)HullV.Add(FVector(P.X*.97,P.Y*.75,-24));HullV.Add(FVector(-80,0,-55));
 TArray<int32> HullT;for(int i=0;i<Rim.Num();i++){int j=(i+1)%Rim.Num();HullT.Append({i,j,j+9,i,j+9,i+9,i+9,j+9,18});}BuildMesh(Hull,HullV,HullT,FLinearColor(.82,.88,.87));
 auto* Deck=Component(Boat,HullMaterial);TArray<FVector> DeckV;DeckV.Add(FVector(0,0,64));for(const auto& P:Rim)DeckV.Add(FVector(P.X*.96,P.Y*.92,64));TArray<int32> DeckT;for(int i=0;i<9;i++)DeckT.Append({0,i+1,(i+1)%9+1});BuildMesh(Deck,DeckV,DeckT,FLinearColor(.64,.66,.61));
 for(int i=0;i<9;i++){const auto A=Rim[i],B=Rim[(i+1)%9];Rod(Boat,HullMaterial,FVector(A.X,A.Y,110),FVector(B.X,B.Y,110),7,FLinearColor(.92,.95,.94));Rod(Boat,HullMaterial,FVector(A.X,A.Y,91),FVector(B.X,B.Y,91),3,FLinearColor(.025,.04,.055));}
 Block(Boat,HullMaterial,FVector(-393,0,84),FVector(20,250,64),FLinearColor(.82,.85,.81));
 for(int Side:{-1,1})Block(Boat,HullMaterial,FVector(-190,Side*128,84),FVector(390,18,56),FLinearColor(.82,.85,.81));
 for(float X:{-265.f,-155.f}){Block(Boat,HullMaterial,FVector(X,0,65),FVector(95,95,2),FLinearColor(.45,.49,.47));Block(Boat,HullMaterial,FVector(X,0,67),FVector(91,91,2),FLinearColor(.72,.74,.69));Rod(Boat,Metal,FVector(X-5,27,69),FVector(X+5,27,69),1.5,FLinearColor(.7,.72,.73));}
 // Open aft cockpit, forward cabin and hardtop rather than the old center console.
 Molded(Boat,HullMaterial,FVector(195,0,115),FVector(275,205,100),FLinearColor(.83,.85,.78));
 Molded(Boat,HullMaterial,FVector(230,0,163),FVector(185,168,12),FLinearColor(.9,.91,.85));
 Block(Boat,Glass,FVector(230,0,172),FVector(60,65,3),FLinearColor(.015,.035,.045));
 Block(Boat,HullMaterial,FVector(68,0,105),FVector(10,70,86),FLinearColor(.30,.26,.20));
 Block(Boat,HullMaterial,FVector(93,75,145),FVector(55,80,70),FLinearColor(.83,.86,.81));
 Block(Boat,HullMaterial,FVector(62,75,172),FVector(5,65,23),FLinearColor(.025,.06,.07));
 for(int Side:{-1,1}){
  Block(Boat,HullMaterial,FVector(-30,Side*72,109),FVector(65,68,32),FLinearColor(.86,.88,.83));
  Block(Boat,HullMaterial,FVector(-62,Side*72,142),FVector(10,68,52),FLinearColor(.86,.88,.83));
  for(float X:{-95.f,145.f})Rod(Boat,Metal,FVector(X,Side*115,75),FVector(X,Side*115,275),3,FLinearColor(.64,.68,.7));
  Rod(Boat,Metal,FVector(125,Side*130,154),FVector(355,Side*68,154),2.4,FLinearColor(.6,.64,.65));
  Rod(Boat,Metal,FVector(355,Side*68,154),FVector(435,0,154),2.4,FLinearColor(.6,.64,.65));
  for(float X:{140.f,250.f,350.f}){float Y=FMath::Lerp(128.f,68.f,(X-125)/230);Rod(Boat,Metal,FVector(X,Side*Y,111),FVector(X,Side*Y,154),2,FLinearColor(.6,.64,.65));}
  auto* Screen=Block(Boat,Windshield,FVector(118,Side*55,187),FVector(5,105,42),FLinearColor(.3,.47,.5));Screen->SetRelativeRotation(FRotator(-18,0,0));
  Rod(Boat,Metal,FVector(108,Side*110,210),FVector(108,0,210),2,FLinearColor(.65,.67,.7));
  Block(Boat,HullMaterial,FVector(-360,Side*85,99),FVector(60,83,42),FLinearColor(.81,.84,.79));
 }
 Molded(Boat,HullMaterial,FVector(25,0,279),FVector(285,248,17),FLinearColor(.89,.91,.85));
 Molded(Boat,HullMaterial,FVector(35,0,303),FVector(55,60,28),FLinearColor(.85,.88,.86));
 // Helm wheel and instrument screens are visible from the driver's viewpoint.
 for(int I=0;I<24;I++){float A=2*PI*I/24,B=2*PI*(I+1)/24;Rod(Boat,Metal,FVector(53,72+22*FMath::Cos(A),155+22*FMath::Sin(A)),FVector(53,72+22*FMath::Cos(B),155+22*FMath::Sin(B)),1.8,FLinearColor(.5,.53,.55));}
 for(int I=0;I<3;I++){float A=2*PI*I/3;Rod(Boat,Metal,FVector(53,72,155),FVector(53,72+21*FMath::Cos(A),155+21*FMath::Sin(A)),1.2,FLinearColor(.55,.57,.6));}
 for(float Y:{47.f,88.f}){Block(Boat,HullMaterial,FVector(58,Y,184),FVector(3,34,23),FLinearColor(.008,.012,.018));Block(Boat,Glass,FVector(56,Y,184),FVector(1,28,17),FLinearColor(.025,.15,.21));}
 Rod(Boat,HullMaterial,FVector(-70,-108,290),FVector(-95,-108,440),1.4,FLinearColor(.84,.87,.85));
 Rod(Boat,HullMaterial,FVector(-70,108,290),FVector(-95,108,440),1.4,FLinearColor(.84,.87,.85));
 for(int Side:{-1,1}){
  const float Y=Side*Physics.P.EngineSpacing*50;
  auto* Motor=Component(Boat,HullMaterial);Motor->SetRelativeLocation(FVector(Physics.P.EngineX*100,Y,0));Motors.Add(Motor);
  auto MotorBlock=[&](FVector P,FVector Size,FLinearColor Color){auto* M=Block(Boat,HullMaterial,P,Size,Color);M->AttachToComponent(Motor,FAttachmentTransformRules::KeepRelativeTransform);return M;};
  auto* Cowl=Molded(Boat,Paint,FVector(-20,0,78),FVector(98,65,112),FLinearColor(.012,.016,.02));Cowl->AttachToComponent(Motor,FAttachmentTransformRules::KeepRelativeTransform);
  MotorBlock(FVector(-10,0,-32),FVector(32,19,105),FLinearColor(.05,.065,.07));
  MotorBlock(FVector(-70,0,80),FVector(2,48,9),FLinearColor(.70,.74,.75));
  MotorBlock(FVector(-30,0,-78),FVector(60,20,20),FLinearColor(.08,.10,.11));
  Label(Boat,Motor,TEXT("SUZUKI"),FVector(-69,0,102),FRotator(0,180,0),9,FColor(210,215,220));
  Label(Boat,Motor,TEXT("300"),FVector(-70,0,84),FRotator(0,180,0),16,FColor::White);
 }
 auto* Foam=GetWorld()->SpawnActor<AActor>();Wake=Component(Foam,HullMaterial);
 Camera=GetWorld()->SpawnActor<ACameraActor>();Camera->GetCameraComponent()->SetFieldOfView(64);Camera->GetCameraComponent()->bConstrainAspectRatio=false;
 auto& PP=Camera->GetCameraComponent()->PostProcessSettings;PP.bOverride_AutoExposureMethod=true;PP.AutoExposureMethod=AEM_Histogram;PP.bOverride_AutoExposureMinBrightness=true;PP.AutoExposureMinBrightness=13.0;PP.bOverride_AutoExposureMaxBrightness=true;PP.AutoExposureMaxBrightness=13.0;PP.bOverride_AutoExposureBias=true;PP.AutoExposureBias=0;PP.bOverride_BloomIntensity=true;PP.BloomIntensity=.18;PP.bOverride_AmbientOcclusionIntensity=true;PP.AmbientOcclusionIntensity=.8;
 if(auto* PC=GetWorld()->GetFirstPlayerController()){PC->SetViewTarget(Camera);PC->bShowMouseCursor=true;PC->bEnableClickEvents=false;PC->SetInputMode(FInputModeGameAndUI());}
 UE_LOG(LogTemp,Display,TEXT("OPEN_WATER_READY WaterMaterial=%s"),*GetNameSafe(WaterMaterial));
}

void AOpenWaterGame::CreateDock(){
 auto* Timber=TimberSurface(this);auto* Metal=Surface(this,.28f,.7f);auto* Paint=Surface(this,.22f);auto* Glass=Surface(this,.1f,.25f);
 auto Platform=[&](const DockPhysics::Dock& D){
  auto* Pier=GetWorld()->SpawnActor<AActor>();
  const float CX=(D.MinX+D.MaxX)*50,CY=(D.MinY+D.MaxY)*50,SX=(D.MaxX-D.MinX)*100,SY=(D.MaxY-D.MinY)*100;
  Block(Pier,HullMaterial,FVector(CX,CY,35),FVector(SX,SY,50),FLinearColor(.23,.20,.15));
  for(float X=D.MinX*100;X<D.MaxX*100;X+=30){const float Width=FMath::Min(28.f,float(D.MaxX*100-X));
   Block(Pier,Timber,FVector(X+Width*.5,CY,64),FVector(Width,SY,8),FLinearColor(.42,.31,.19));}
  for(float X:{float(D.MinX*100+18),float(D.MaxX*100-18)})for(float Y:{float(D.MinY*100+15),float(D.MaxY*100-15)}){
   Rod(Pier,HullMaterial,FVector(X,Y,-180),FVector(X,Y,145),10,FLinearColor(.23,.17,.10));
   Block(Pier,HullMaterial,FVector(X,Y,149),FVector(24,24,8),FLinearColor(.82,.83,.77));}
  if(SX>SY)for(float X=D.MinX*100+100;X<D.MaxX*100;X+=240){
   const float Face=CY>0?D.MinY*100+8:D.MaxY*100-8;
   Block(Pier,HullMaterial,FVector(X,Face,38),FVector(65,16,62),FLinearColor(.035,.05,.06));
   Rod(Pier,Metal,FVector(X,CY,68),FVector(X,CY,78),3,FLinearColor(.5,.53,.55));
   Rod(Pier,Metal,FVector(X-14,CY,79),FVector(X+14,CY,79),3,FLinearColor(.5,.53,.55));}
  return Pier;
 };
 auto* Back=Platform(Physics.Slip.Back);for(const auto& D:Physics.Slip.Fingers)Platform(D);
 Block(Back,HullMaterial,FVector(-692,0,125),FVector(12,180,65),FLinearColor(.02,.12,.14));
 Label(Back,nullptr,TEXT("SLIP 07"),FVector(-684,0,143),FRotator::ZeroRotator,24,FColor(235,239,224));
 Label(Back,nullptr,TEXT("BACK IN"),FVector(-684,0,113),FRotator::ZeroRotator,14,FColor(130,209,197));
 Block(Back,HullMaterial,FVector(-704,0,38),FVector(8,180,60),FLinearColor(.035,.05,.06));
 // Two tied-up boats share the same hull/outboard footprint as their collision shapes.
 for(int Side=0;Side<2;Side++){
  auto* Neighbor=GetWorld()->SpawnActor<AActor>();auto* HullMesh=Component(Neighbor,Paint);
  const auto Outline=DockPhysics::Hull(Physics.P);TArray<FVector> V;TArray<int32> Tri;
  for(auto P:Outline)V.Add(FVector(P.X*100,P.Y*100,110));
  for(auto P:Outline)V.Add(FVector(P.X*97,P.Y*75,-24));V.Add(FVector(-80,0,-55));
  for(int I=0;I<9;I++){int J=(I+1)%9;Tri.Append({I,J,J+9,I,J+9,I+9,I+9,J+9,18});}
  BuildMesh(HullMesh,V,Tri,Side==0?FLinearColor(.035,.10,.16):FLinearColor(.73,.79,.73));
  auto* Deck=Component(Neighbor,HullMaterial);TArray<FVector> DV={FVector(0,0,70)};TArray<int32> DT;
  for(auto P:Outline)DV.Add(FVector(P.X*96,P.Y*92,70));
  for(int I=0;I<9;I++)DT.Append({0,I+1,(I+1)%9+1});BuildMesh(Deck,DV,DT,FLinearColor(.76,.76,.68));
  for(int I=0;I<9;I++){auto A=Outline[I],B=Outline[(I+1)%9];Rod(Neighbor,HullMaterial,FVector(A.X*100,A.Y*100,110),FVector(B.X*100,B.Y*100,110),6,FLinearColor(.91,.93,.86));}
  Molded(Neighbor,HullMaterial,FVector(160,0,126),FVector(300,205,110),FLinearColor(.88,.89,.81));
  Block(Neighbor,Glass,FVector(78,0,197),FVector(105,185,54),FLinearColor(.025,.065,.08));
  Molded(Neighbor,HullMaterial,FVector(20,0,257),FVector(275,230,15),FLinearColor(.91,.93,.87));
  for(int Sign:{-1,1}){
   for(float X:{-90.f,130.f})Rod(Neighbor,Metal,FVector(X,Sign*108,76),FVector(X,Sign*108,255),3,FLinearColor(.62,.65,.65));
   Rod(Neighbor,Metal,FVector(135,Sign*128,148),FVector(345,Sign*70,148),2.5,FLinearColor(.62,.65,.65));
   Rod(Neighbor,Metal,FVector(345,Sign*70,148),FVector(435,0,148),2.5,FLinearColor(.62,.65,.65));
   auto* Motor=Molded(Neighbor,Paint,FVector(Physics.P.EngineX*100-20,Sign*40,78),FVector(98,65,112),FLinearColor(.04,.05,.055));
   (void)Motor;
   Block(Neighbor,HullMaterial,FVector(-355,Sign*84,94),FVector(65,80,40),FLinearColor(.85,.86,.79));
  }
  const auto P=Physics.Slip.Neighbors[Side];Neighbor->SetActorLocation(FVector(P.X*100,P.Y*100,0));
  Label(Neighbor,nullptr,Side==0?TEXT("SEA GLASS"):TEXT("NORTH STAR"),FVector(-411,0,92),FRotator(0,180,0),15,FColor(235,240,224));
  // Short mooring lines terminate at the adjacent finger pier.
  const float Inner=Side==0?1.f:-1.f;
  for(float X:{-330.f,150.f})Rod(Neighbor,HullMaterial,FVector(X,Inner*130,109),FVector(X-70,Inner*195,78),1.5,FLinearColor(.66,.59,.41));
 }
 auto* Shore=GetWorld()->SpawnActor<AActor>();
 for(int I=0;I<11;I++){const float X=-65000+I*13000,H=220+120*FMath::Sin(I*2.1);Molded(Shore,HullMaterial,FVector(X,85000,-100),FVector(20000,21000,H*3),FLinearColor(.12,.18,.13));}
}

bool AOpenWaterGame::SaveCalibration(){
 auto Root=MakeShared<FJsonObject>();Root->SetNumberField(TEXT("version"),2);Root->SetBoolField(TEXT("swap"),Swap);
 Root->SetBoolField(TEXT("complete"),Calibrated);Root->SetNumberField(TEXT("next_step"),CaptureStep);
 TArray<TSharedPtr<FJsonValue>> Sensors;
 for(int I=0;I<2;I++){
  auto S=MakeShared<FJsonObject>();
  auto Vector=[&](const TCHAR* Key,FVector V){TArray<TSharedPtr<FJsonValue>> A;A.Add(MakeShared<FJsonValueNumber>(V.X));A.Add(MakeShared<FJsonValueNumber>(V.Y));A.Add(MakeShared<FJsonValueNumber>(V.Z));S->SetArrayField(Key,A);};
  Vector(TEXT("neutral"),Neutral[I]);Vector(TEXT("axis"),Axis[I]);
  S->SetNumberField(TEXT("forward_idle"),ForwardIdle[I]);S->SetNumberField(TEXT("forward_full"),ForwardRange[I]);
  S->SetNumberField(TEXT("forward_idle_upper"),ForwardIdleUpper[I]);
  S->SetNumberField(TEXT("neutral_return"),NeutralReturn[I]);
  S->SetNumberField(TEXT("reverse_idle"),ReverseIdle[I]);S->SetNumberField(TEXT("reverse_full"),ReverseRange[I]);Sensors.Add(MakeShared<FJsonValueObject>(S));
 }
 Root->SetArrayField(TEXT("sensors"),Sensors);FString JSON;auto Writer=TJsonWriterFactory<>::Create(&JSON);FJsonSerializer::Serialize(Root,Writer);
 const FString Checkpoint=FPaths::ProjectSavedDir()/TEXT("OpenWaterCalibrationProgress.json");
 const FString Path=Calibrated?FPaths::ProjectSavedDir()/TEXT("OpenWaterCalibration.json"):Checkpoint;
 const FString Temp=Path+TEXT(".tmp");
 if(!FFileHelper::SaveStringToFile(JSON,*Temp)||!IFileManager::Get().Move(*Path,*Temp,true,true))return false;
 if(Calibrated)IFileManager::Get().Delete(*Checkpoint,false,true);
 return true;
}
bool AOpenWaterGame::LoadCalibration(){
 const FString Checkpoint=FPaths::ProjectSavedDir()/TEXT("OpenWaterCalibrationProgress.json");
 const FString Path=IFileManager::Get().FileExists(*Checkpoint)?Checkpoint:FPaths::ProjectSavedDir()/TEXT("OpenWaterCalibration.json");
 FString JSON;if(!FFileHelper::LoadFileToString(JSON,*Path))return false;
 TSharedPtr<FJsonObject> Root;auto Reader=TJsonReaderFactory<>::Create(JSON);if(!FJsonSerializer::Deserialize(Reader,Root)||!Root.IsValid())return false;
 double Version=0;if(!Root->TryGetNumberField(TEXT("version"),Version)||(Version!=1&&Version!=2))return false;
 bool Complete=true;double Step=-1;
 if(Version==2&&(!Root->TryGetBoolField(TEXT("complete"),Complete)||!Root->TryGetNumberField(TEXT("next_step"),Step)))return false;
 if((Complete&&Step!=-1)||(!Complete&&(Step<0||Step>6||Step!=FMath::FloorToDouble(Step))))return false;
 FVector LoadedNeutral[2],LoadedAxis[2];float FIValues[2],FFValues[2],RIValues[2],RFValues[2],UpperValues[2],NeutralValues[2];
 const TArray<TSharedPtr<FJsonValue>>* Sensors;if(!Root->TryGetArrayField(TEXT("sensors"),Sensors)||Sensors->Num()!=2)return false;
 for(int I=0;I<2;I++){
  auto S=(*Sensors)[I]->AsObject();if(!S.IsValid())return false;
  auto Vector=[&](const TCHAR* Key,FVector& V){const TArray<TSharedPtr<FJsonValue>>* A;if(!S->TryGetArrayField(Key,A)||A->Num()!=3)return false;
   double X,Y,Z;if(!(*A)[0]->TryGetNumber(X)||!(*A)[1]->TryGetNumber(Y)||!(*A)[2]->TryGetNumber(Z))return false;
   V=FVector(X,Y,Z);return !V.ContainsNaN()&&FMath::Abs(V.Size()-1)<.01;};
  if(!Vector(TEXT("neutral"),LoadedNeutral[I])||!Vector(TEXT("axis"),LoadedAxis[I]))return false;
  if((Complete||Step>=2)&&FMath::Abs(FVector::DotProduct(LoadedNeutral[I],LoadedAxis[I]))>.02)return false;
  double FI,FF,RI,RF;if(!S->TryGetNumberField(TEXT("forward_idle"),FI)||!S->TryGetNumberField(TEXT("forward_full"),FF)||!S->TryGetNumberField(TEXT("reverse_idle"),RI)||!S->TryGetNumberField(TEXT("reverse_full"),RF))return false;
  double Upper=FI;if(Version==2&&!S->TryGetNumberField(TEXT("forward_idle_upper"),Upper))return false;
  double NR=0;S->TryGetNumberField(TEXT("neutral_return"),NR);if(!FMath::IsFinite(NR)||FMath::Abs(NR)>8)return false;
  if(!FMath::IsFinite(FI)||!FMath::IsFinite(FF)||!FMath::IsFinite(RI)||!FMath::IsFinite(RF)||!FMath::IsFinite(Upper))return false;
  if((Complete||Step>=2)&&(FI<4||FI>120||Upper<FI))return false;
  if((Complete||Step>=3)&&(FF<Upper+5||FF>165))return false;
  if((Complete||Step>=6)&&(RI<4||RI>120))return false;
  if(Complete&&(RF<RI+5||RF>165))return false;
  if((Complete||Step>=5)&&FI<FMath::Max(0.,NR)+4)return false;
  if((Complete||Step>=6)&&RI<-FMath::Min(0.,NR)+4)return false;
  FIValues[I]=FI;FFValues[I]=FF;RIValues[I]=RI;RFValues[I]=RF;UpperValues[I]=Upper;NeutralValues[I]=NR;
 }
 for(int I=0;I<2;I++){
  Neutral[I]=LoadedNeutral[I];Axis[I]=LoadedAxis[I];ForwardIdle[I]=FIValues[I];ForwardRange[I]=FFValues[I];
  ReverseIdle[I]=RIValues[I];ReverseRange[I]=RFValues[I];ForwardIdleUpper[I]=UpperValues[I];
  NeutralReturn[I]=NeutralValues[I];
 }
 Root->TryGetBoolField(TEXT("swap"),Swap);Calibrated=Complete;CaptureStep=Complete?-1:(int)Step;return true;
}

void AOpenWaterGame::PollSensors(){
 Busy=true;LastPoll=FPlatformTime::Seconds();TWeakObjectPtr<AOpenWaterGame> Weak(this);
 auto Req=FHttpModule::Get().CreateRequest();Req->SetURL(TEXT("http://127.0.0.1:8766/api/state"));Req->SetVerb(TEXT("GET"));Req->SetTimeout(.65);
 Req->OnProcessRequestComplete().BindLambda([Weak](FHttpRequestPtr Request,FHttpResponsePtr Response,bool OK){
  if(!Weak.IsValid())return;auto* G=Weak.Get();G->Busy=false;
  if(!OK||!Response.IsValid()||Response->GetResponseCode()!=200)return;
  TSharedPtr<FJsonObject> Root;auto Reader=TJsonReaderFactory<>::Create(Response->GetContentAsString());if(!FJsonSerializer::Deserialize(Reader,Root)||!Root.IsValid())return;
  double Rate=0;Root->TryGetNumberField(TEXT("rate"),Rate);G->Rate=Rate;
  const TArray<TSharedPtr<FJsonValue>>* Sensors;if(!Root->TryGetArrayField(TEXT("sensors"),Sensors))return;
  for(const auto& Entry:*Sensors){const auto S=Entry->AsObject();if(!S.IsValid())continue;double C=-1,A=0;bool Live=false;
   if(!S->TryGetNumberField(TEXT("channel"),C)||!S->TryGetNumberField(TEXT("address"),A)||A!=106||C<0||C>1)continue;
   S->TryGetBoolField(TEXT("live"),Live);if(!Live)continue;const TArray<TSharedPtr<FJsonValue>>* V;if(!S->TryGetArrayField(TEXT("gravity"),V)||V->Num()!=3)continue;
   FVector Gravity((*V)[0]->AsNumber(),(*V)[1]->AsNumber(),(*V)[2]->AsNumber());if(Gravity.ContainsNaN()||Gravity.Size()<.5)continue;
   int Side=(int)C;G->Gravity[Side]=Gravity.GetSafeNormal();G->LastData[Side]=FPlatformTime::Seconds();
  }
 });Req->ProcessRequest();
}
float AOpenWaterGame::SignedAngle(int Side)const{
 return FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Axis[Side],FVector::CrossProduct(Neutral[Side],Gravity[Side])),FVector::DotProduct(Neutral[Side],Gravity[Side])));
}
void AOpenWaterGame::Capture(){
 if(CaptureStep<0||CaptureStep>6)return;
 if(!Live[0]||!Live[1]){Message=TEXT("Both sensors must be connected before capturing a pose.");return;}
 if(CaptureStep==0){
  for(int i=0;i<2;i++){Neutral[i]=Gravity[i];NeutralReturn[i]=0;}
 }else if(CaptureStep==1){
  for(int i=0;i<2;i++){const float A=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Neutral[i],Gravity[i]),-1.,1.)));
   if(A<4||A>120){Message=TEXT("2 / 7   Use the FIRST FORWARD CLICK, with more travel left (at least 4 deg from neutral).");return;}}
  for(int i=0;i<2;i++){Axis[i]=FVector::CrossProduct(Neutral[i],Gravity[i]).GetSafeNormal();ForwardIdle[i]=ForwardIdleUpper[i]=SignedAngle(i);}
 }else if(CaptureStep==2){
  for(int i=0;i<2;i++){const float A=SignedAngle(i);if(A<ForwardIdle[i]+5||A>165){Message=TEXT("3 / 7   FULL FORWARD must be beyond the first click. If already at the end, press N to restart.");return;}}
  for(int i=0;i<2;i++)ForwardRange[i]=SignedAngle(i);
 }else if(CaptureStep==3){
  for(int i=0;i<2;i++){
   if(!DockThrottle::AcceptIdleReturn(ForwardIdle[i],ForwardRange[i],SignedAngle(i))){
    Message=FString::Printf(TEXT("4 / 7   %s: return to first forward click (now %.1f, first %.1f deg). Check sensor is fixed."),i==0?TEXT("LEFT"):TEXT("RIGHT"),SignedAngle(i),ForwardIdle[i]);return;}}
  for(int i=0;i<2;i++){const float Returned=SignedAngle(i);ForwardIdleUpper[i]=FMath::Max(ForwardIdle[i],Returned);ForwardIdle[i]=FMath::Min(ForwardIdle[i],Returned);}
 }else if(CaptureStep==4){
  for(int i=0;i<2;i++){const float A=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Neutral[i],Gravity[i]),-1.,1.)));
   if(!DockThrottle::AcceptNeutralReturn(ForwardIdle[i],A)||SignedAngle(i)>ForwardIdle[i]-4){Message=TEXT("5 / 7   Return BOTH to the CENTER NEUTRAL CLICK. Check sensors remain fixed.");return;}}
  for(int i=0;i<2;i++)NeutralReturn[i]=SignedAngle(i);
 }else if(CaptureStep==5){
  for(int i=0;i<2;i++){const float A=SignedAngle(i);if(A>FMath::Min(0.f,NeutralReturn[i])-4||A<-120){Message=TEXT("6 / 7   FIRST REVERSE CLICK, past neutral. Leave more travel for full reverse.");return;}}
  for(int i=0;i<2;i++)ReverseIdle[i]=-SignedAngle(i);
 }else if(CaptureStep==6){
  for(int i=0;i<2;i++){const float A=-SignedAngle(i);if(A<ReverseIdle[i]+5||A>165){Message=TEXT("7 / 7   FULL REVERSE must be beyond the reverse click. If already at the end, press N to restart.");return;}}
  for(int i=0;i<2;i++)ReverseRange[i]=-SignedAngle(i);
  Calibrated=true;CaptureStep=-1;Message=TEXT("Gear positions learned. Return BOTH to neutral, then press Space to start.");
  if(!SaveCalibration())Message+=TEXT(" Could not save calibration to disk.");
  UE_LOG(LogTemp,Display,TEXT("GEARS_CALIBRATED F idle %.1f %.1f full %.1f %.1f R idle %.1f %.1f full %.1f %.1f"),ForwardIdle[0],ForwardIdle[1],ForwardRange[0],ForwardRange[1],ReverseIdle[0],ReverseIdle[1],ReverseRange[0],ReverseRange[1]);
  return;
 }
 CaptureStep++;
 ShowCalibrationStep();
 if(!SaveCalibration())Message+=TEXT(" Could not save this step.");
}
void AOpenWaterGame::ShowCalibrationStep(){
 const TCHAR* Prompts[]={TEXT("1 / 7   BOTH handles at NEUTRAL. Hold still, then capture."),TEXT("2 / 7   FIRST FORWARD CLICK on BOTH handles. Leave more travel for full forward."),
  TEXT("3 / 7   Move BOTH to FULL FORWARD, at their normal end stops."),
  TEXT("4 / 7   Return BOTH to the FIRST FORWARD CLICK. Capture learns the return position."),
  TEXT("5 / 7   Return BOTH to the CENTER NEUTRAL CLICK."),
  TEXT("6 / 7   FIRST REVERSE CLICK on BOTH handles. Leave more travel for full reverse."),
  TEXT("7 / 7   Move BOTH to FULL REVERSE, at their normal end stops.")};
 if(CaptureStep>=0&&CaptureStep<=6)Message=Prompts[CaptureStep];
}
void AOpenWaterGame::Action(FName Name){
 UE_LOG(LogTemp,Display,TEXT("Helm action: %s"),*Name.ToString());
 if(Name==TEXT("Capture"))Capture();
 if(Name==TEXT("Calibrate")){CaptureStep=0;Calibrated=false;Running=false;Physics.Disengage();Gear[0]=Gear[1]=0;Power[0]=Power[1]=Throttle[0]=Throttle[1]=Engine[0]=Engine[1]=0;ShowCalibrationStep();if(!SaveCalibration())Message+=TEXT(" Could not save this step.");}
 if(Name==TEXT("Run")){
  if(Running){Running=false;Physics.Disengage();Message=TEXT("Paused. Space resumes when both controls are neutral.");}
  else if(Calibrated&&Live[0]&&Live[1]&&Gear[0]==0&&Gear[1]==0){Running=true;Message=TEXT("Live controls: back into slip 07. H looks aft or forward; arrows steer; B centers the wheel.");}
  else Message=TEXT("Complete all seven calibration steps and return BOTH controls to neutral before starting.");
 }
 if(Name==TEXT("Reset")){Physics.Reset();Steer=0;View=0;LookAft=false;HeadYaw=0;DockedSeconds=0;Engine[0]=Engine[1]=0;Running=false;Message=TEXT("Boat reset. Return both controls to neutral, then press Space.");}
 if(Name==TEXT("View"))View=(View+1)%3;
 if(Name==TEXT("Look")){View=0;LookAft=!LookAft;}
 if(Name==TEXT("Center"))Steer=0;
 if(Name==TEXT("Weather")){
  Conditions=(Conditions+1)%3;Running=false;
  Physics.E.Wind=Conditions?DockPhysics::Vec{0,4.1155}:DockPhysics::Vec{};
  Physics.E.Current=Conditions==2?DockPhysics::Vec{.2572,0}:DockPhysics::Vec{};
  Physics.Reset();Steer=0;DockedSeconds=0;
  Message=Conditions==0?TEXT("Calm water. Return both to neutral and Space to start."):Conditions==1?TEXT("8 kn crosswind across the slip. Return both to neutral and Space to start."):TEXT("8 kn crosswind + 0.5 kn current out of the slip. Neutral, then Space to start.");
 }
 if(Name==TEXT("Swap")){Swap=!Swap;SaveCalibration();Running=false;Physics.Disengage();Engine[0]=Engine[1]=0;Message=TEXT("Engine assignments swapped. Return controls to neutral before starting.");}
}
void AOpenWaterGame::UpdateSea(float T){
 const FVector Center(FMath::GridSnap(Position.X,200.),FMath::GridSnap(Position.Y,200.),0);Sea->SetWorldLocation(Center);
 for(int i=0;i<SeaVertices.Num();i++){auto& V=SeaVertices[i];float X=V.X+Center.X,Y=V.Y+Center.Y;float Fade=1-FMath::Clamp((FMath::Max(FMath::Abs(V.X),FMath::Abs(V.Y))-9000)/8000.,0.,1.);V.Z=Wave(X,Y,T)*Fade;SeaNormals[i]=FVector(-Fade*(Wave(X+5,Y,T)-Wave(X-5,Y,T))/10,-Fade*(Wave(X,Y+5,T)-Wave(X,Y-5,T))/10,1).GetSafeNormal();}
 Sea->UpdateMeshSection_LinearColor(0,SeaVertices,SeaNormals,SeaUV,SeaColors,TArray<FProcMeshTangent>());
 const float V=Velocity.Size();const bool Wash=FMath::Abs(Physics.S.Engines[0].Thrust)>10||FMath::Abs(Physics.S.Engines[1].Thrust)>10;Wake->SetVisibility(V>.15||Wash);
 if(V>.15||Wash){TArray<FVector> Points;TArray<int32> Tri;const FVector F(FMath::Cos(Yaw),FMath::Sin(Yaw),0),R(-F.Y,F.X,0),P(Position.X,Position.Y,0);
  if(V>.15)for(int side:{-1,1})for(int j=0;j<35;j++){
   const float d=j/34.f,Length=500+V*400,Direction=Physics.S.U<0?-1.f:1.f;
   FVector C=P-F*(Direction*(400+d*Length))+R*(side*(110+d*Length*.16));C.Z=Wave(C.X,C.Y,T)+2;
   const float Width=(3+V*3)*(1-d);int I=Points.Num();Points.Add(C-R*Width);Points.Add(C+R*Width);if(j>0)Tri.Append({I-2,I,I+1,I-2,I+1,I-1});
  }
  // Separate prop wash follows actual engine thrust, including idle while nearly stationary.
  for(int EngineIndex=0;EngineIndex<2;EngineIndex++){
   const float Thrust=Physics.S.Engines[EngineIndex].Thrust;if(FMath::Abs(Thrust)<10)continue;
   const float Strength=FMath::Clamp(FMath::Abs(Thrust)/2500.,.08,1.),Direction=Thrust>0?1.f:-1.f,Helm=Physics.S.Helm;
   const FVector Flow=-Direction*(F*FMath::Cos(Helm)-R*FMath::Sin(Helm));
   const FVector Origin=P+F*(Physics.P.EngineX*100-35)+R*((EngineIndex==0?-1:1)*Physics.P.EngineSpacing*50);
   for(int j=0;j<26;j++){
    const float d=j/25.f;FVector C=Origin+Flow*(d*(120+Strength*420))+R*(FMath::Sin(d*24-T*5+EngineIndex)*d*6);
    C.Z=Wave(C.X,C.Y,T)+3;const float Width=(6+Strength*14)*(1-d)*(.75+.25*FMath::Sin(d*45-T*7));
    const int I=Points.Num();Points.Add(C-R*Width);Points.Add(C+R*Width);if(j>0)Tri.Append({I-2,I,I+1,I-2,I+1,I-1});
   }
  }
  BuildMesh(Wake,Points,Tri,FLinearColor(.55,.71,.7));
 }
}
void AOpenWaterGame::Tick(float Dt){
 Super::Tick(Dt);const double Now=FPlatformTime::Seconds();if(!Busy&&Now-LastPoll>.035)PollSensors();
 for(int i=0;i<2;i++){
  Live[i]=LastData[i]>0&&Now-LastData[i]<.5;
  Angle[i]=(Calibrated||CaptureStep>=2)?SignedAngle(i):FMath::RadiansToDegrees(FMath::Atan2(-Gravity[i].X,FMath::Sqrt(Gravity[i].Y*Gravity[i].Y+Gravity[i].Z*Gravity[i].Z)));
  const auto Reading=(Calibrated&&Live[i])?DockThrottle::Evaluate(Angle[i],ForwardIdle[i],ForwardRange[i],ReverseIdle[i],ReverseRange[i],Gear[i],ForwardIdleUpper[i],NeutralReturn[i]):DockThrottle::Reading{};
  Gear[i]=Reading.Gear;Power[i]=Reading.Power;Throttle[i]=Reading.Demand;
 }
 if((!Live[0]||!Live[1])&&Running){Running=false;Physics.Disengage();Throttle[0]=Throttle[1]=Engine[0]=Engine[1]=0;Message=TEXT("Sensor connection lost. Paused; reconnect and return both controls to neutral.");}
 if(auto* PC=GetWorld()->GetFirstPlayerController()){
  if(PC->WasInputKeyJustPressed(EKeys::SpaceBar))Action(CaptureStep>=0?TEXT("Capture"):TEXT("Run"));
  if(PC->WasInputKeyJustPressed(EKeys::N))Action(TEXT("Calibrate"));if(PC->WasInputKeyJustPressed(EKeys::R))Action(TEXT("Reset"));if(PC->WasInputKeyJustPressed(EKeys::V))Action(TEXT("View"));if(PC->WasInputKeyJustPressed(EKeys::X))Action(TEXT("Swap"));
  // Hydraulic helm holds its position when released; B explicitly centers it.
  if(PC->WasInputKeyJustPressed(EKeys::B))Action(TEXT("Center"));
  if(PC->WasInputKeyJustPressed(EKeys::H))Action(TEXT("Look"));
  if(PC->WasInputKeyJustPressed(EKeys::W))Action(TEXT("Weather"));
  const float Wheel=(PC->IsInputKeyDown(EKeys::Right)?1.f:0.f)-(PC->IsInputKeyDown(EKeys::Left)?1.f:0.f);
  Steer=FMath::Clamp(Steer+Wheel*25*FMath::Min(Dt,.1f),-30.f,30.f);
 }
 if(Running){
  DockPhysics::Controls C;C.Helm=FMath::DegreesToRadians(Steer);
  for(int i=0;i<2;i++){const int Sensor=Swap?1-i:i;C.Gear[i]=Gear[Sensor];C.Power[i]=Power[Sensor];}
  Physics.Advance(Dt,C);
  DockedSeconds=DockPhysics::InSlip(Physics.S,Physics.P,Physics.E,Physics.Slip)&&Gear[0]==0&&Gear[1]==0?DockedSeconds+FMath::Min(Dt,.1f):0;
 }
 const auto& Motion=Physics.S;const auto Ground=DockPhysics::GroundVelocity(Motion,Physics.E);
 Position=FVector2D(Motion.Position.X*100,Motion.Position.Y*100);Velocity=FVector2D(Ground.X,Ground.Y);
 Yaw=Motion.Yaw;YawRate=Motion.R;
 for(int i=0;i<2;i++)Engine[i]=Motion.Engines[i].Thrust/Physics.P.MaxThrust;
 Dt=FMath::Min(Dt,.05f);const FVector2D F(FMath::Cos(Yaw),FMath::Sin(Yaw)),R(-F.Y,F.X);
 Speed=Velocity.Size()*1.94384;Heading=FMath::Fmod(FMath::RadiansToDegrees(Yaw)+36000.f,360.f);
 const float T=GetWorld()->GetTimeSeconds(),Z=Wave(Position.X,Position.Y,T);
 const float Pitch=FMath::RadiansToDegrees(FMath::Atan2(Wave(Position.X+F.X*300,Position.Y+F.Y*300,T)-Wave(Position.X-F.X*300,Position.Y-F.Y*300,T),600));
 Boat->SetActorLocation(FVector(Position.X,Position.Y,Z));Boat->SetActorRotation(FRotator(Pitch,FMath::RadiansToDegrees(Yaw),1.2*FMath::Sin(T*.65)-YawRate*5));for(auto* M:Motors)M->SetRelativeRotation(FRotator(0,-FMath::RadiansToDegrees(Motion.Helm),0));
 FVector B(Position.X,Position.Y,Z),Fw(F.X,F.Y,0),Right(R.X,R.Y,0),Location,Target;
 HeadYaw=FMath::FInterpConstantTo(HeadYaw,LookAft?180.f:0.f,Dt,360.f);
 if(View==0){
  // Eye stays at the starboard helm; only head orientation changes.
  Camera->SetActorLocation(Boat->GetActorTransform().TransformPosition(FVector(-45,72,229)));
  const FRotator Head(-8-FMath::Sin(FMath::DegreesToRadians(HeadYaw*.5f))*7,HeadYaw,0);
  Camera->SetActorRotation(Boat->GetActorQuat()*Head.Quaternion());Camera->GetCameraComponent()->SetFieldOfView(88);
 }else{
  if(View==1){Location=B-Fw*1400-Right*580+FVector(0,0,660);Target=B+Fw*260+Right*230+FVector(0,0,80);}
  else{Location=B+FVector(-500,0,2800);Target=B;}
  Camera->SetActorLocation(Location);Camera->SetActorRotation((Target-Location).Rotation());Camera->GetCameraComponent()->SetFieldOfView(View==1?68:75);
 }

 if(Now-LastSea>.05){LastSea=Now;UpdateSea(T);}
 if(Now-LastLog>.1){LastLog=Now;const FString State=FString::Printf(TEXT("{\"live\":[%s,%s],\"calibrated\":%s,\"running\":%s,\"step\":%d,\"angles\":[%.2f,%.2f],\"gear\":[%d,%d],\"power\":[%.3f,%.3f],\"throttle\":[%.3f,%.3f],\"forward_idle\":[%.2f,%.2f],\"forward_full\":[%.2f,%.2f],\"reverse_idle\":[%.2f,%.2f],\"reverse_full\":[%.2f,%.2f],\"heading_deg\":%.2f,\"yaw_rate_deg\":%.3f,\"engine_force_n\":[%.1f,%.1f],\"engine_rpm\":[%.1f,%.1f],\"engaged_gear\":[%d,%d],\"surge_ms\":%.4f,\"idle_reference_knots\":%.2f,\"physics_version\":3,\"view\":%d,\"looking_aft\":%s,\"head_yaw\":%.1f,\"docked\":%s,\"contact_kind\":%d,\"helm_deg\":%.1f,\"conditions\":%d,\"contact\":%s,\"impact_ms\":%.3f,\"knots\":%.2f,\"position_cm\":[%.2f,%.2f],\"water_material\":\"%s\"}"),Live[0]?TEXT("true"):TEXT("false"),Live[1]?TEXT("true"):TEXT("false"),Calibrated?TEXT("true"):TEXT("false"),Running?TEXT("true"):TEXT("false"),CaptureStep,Angle[0],Angle[1],Gear[0],Gear[1],Power[0],Power[1],Throttle[0],Throttle[1],ForwardIdle[0],ForwardIdle[1],ForwardRange[0],ForwardRange[1],ReverseIdle[0],ReverseIdle[1],ReverseRange[0],ReverseRange[1],Heading,FMath::RadiansToDegrees(YawRate),Motion.Engines[0].Thrust,Motion.Engines[1].Thrust,Motion.Engines[0].RPM,Motion.Engines[1].RPM,Motion.Engines[0].Gear,Motion.Engines[1].Gear,Motion.U,Physics.P.ReferenceIdleKnots,View,LookAft?TEXT("true"):TEXT("false"),HeadYaw,DockedSeconds>2?TEXT("true"):TEXT("false"),Motion.ContactKind,FMath::RadiansToDegrees(Motion.Helm),Conditions,Motion.Contact?TEXT("true"):TEXT("false"),Motion.ImpactSpeed,Speed,Position.X,Position.Y,*GetNameSafe(WaterMaterial));FFileHelper::SaveStringToFile(State,*(FPaths::ProjectSavedDir()/TEXT("OpenWaterState.json")));}
}

void AOpenWaterHUD::DrawHUD(){
 Super::DrawHUD();auto* G=Cast<AOpenWaterGame>(GetWorld()->GetAuthGameMode());if(!G||!Canvas)return;
 if(!Controls.IsValid()&&GetWorld()->GetGameViewport()){Controls=SNew(SHelmControls);GetWorld()->GetGameViewport()->AddViewportWidgetContent(Controls.ToSharedRef(),100);}
 if(Controls.IsValid()){Controls->Buttons.Reset();Controls->CanvasSize=FVector2D(Canvas->SizeX,Canvas->SizeY);Controls->Game=G;}
 const float W=Canvas->SizeX,H=Canvas->SizeY;const FLinearColor Ink(.025,.055,.07,.86),White(.9,.95,.96),Muted(.61,.74,.77),Orange(.94,.45,.22),Blue(.24,.7,.9),Green(.25,.87,.64);
 auto Text=[&](const FString& S,float X,float Y,float Scale,FLinearColor Color){DrawText(S,Color,X,Y,GEngine->GetMediumFont(),Scale,false);};
 auto Button=[&](FName Name,const FString& Label,float X,float Y,float Width){DrawRect(Name==TEXT("Look")?FLinearColor(.06,.32,.35,.97):FLinearColor(.045,.13,.16,.95),X,Y,Width,36);Text(Label,X+12,Y+8,.85,White);if(Controls.IsValid())Controls->Buttons.Add({Name,FVector2D(X,Y),FVector2D(Width,36)});};
 DrawRect(Ink,24,22,245,72);Text(TEXT("SAILFISH 28"),40,32,1.25,White);
 Text(G->View==0?(G->LookAft?TEXT("AT THE HELM / LOOKING AFT"):TEXT("AT THE HELM / LOOKING FORWARD")):G->View==1?TEXT("OUTSIDE VIEW"):TEXT("OVERHEAD VIEW"),40,65,.74,Muted);
 Button(TEXT("Look"),G->LookAft?TEXT("Look forward  [H]"):TEXT("Look backward  [H]"),W*.5-125,24,250);
 if(G->Calibrated)Button(TEXT("Run"),G->Running?TEXT("Pause  [Space]"):TEXT("Start  [Space]"),W*.5-90,66,180);
 DrawRect(Ink,W-240,22,216,72);Text(FString::Printf(TEXT("%.2f kn   %03.0f deg"),G->Speed,G->Heading),W-225,32,1.15,White);
 Text(G->Live[0]&&G->Live[1]?TEXT("Both throttle sensors connected"):TEXT("Connect both throttle sensors"),W-225,65,.74,G->Live[0]&&G->Live[1]?Muted:Orange);
 if(!G->Running){
  const float BannerWidth=FMath::Min(W-48,890.f);DrawRect(Ink,24,112,BannerWidth,G->Calibrated?42:82);
  Text(G->Message,38,124,.79,White);
  if(G->CaptureStep>=0&&G->CaptureStep<7){const TCHAR* Labels[]={TEXT("1. Capture neutral  [Space]"),TEXT("2. Capture F gear / idle  [Space]"),TEXT("3. Capture full forward  [Space]"),TEXT("4. Capture F gear return  [Space]"),TEXT("5. Confirm neutral  [Space]"),TEXT("6. Capture R gear / idle  [Space]"),TEXT("7. Capture full reverse  [Space]")};Button(TEXT("Capture"),Labels[G->CaptureStep],38,152,330);}
 }
 const float PW=FMath::Min(305.f,(W-390)/2),Y=H-163;
 for(int I=0;I<2;I++){
  const float X=I==0?24:W-24-PW;const int Sensor=G->Swap?1-I:I;const int Gear=G->Gear[Sensor];const auto& Engine=G->Physics.S.Engines[I];const FLinearColor C=I==0?Orange:Blue;
  DrawRect(Ink,X,Y,PW,96);Text(I==0?TEXT("LEFT ENGINE / PORT"):TEXT("RIGHT ENGINE / STARBOARD"),X+13,Y+9,.78,C);
  FString Status=Gear==0?TEXT("NEUTRAL"):FString::Printf(TEXT("%s  %s"),Gear>0?TEXT("FORWARD"):TEXT("REVERSE"),G->Power[Sensor]<.005?TEXT("IDLE"):*FString::Printf(TEXT("%.0f%%"),G->Power[Sensor]*100));
  if(G->Running&&Gear!=0&&Engine.Gear!=Gear)Status=TEXT("ENGAGING GEAR");
  if(!G->Calibrated)Status=TEXT("CALIBRATING");if(!G->Live[Sensor])Status=TEXT("SENSOR OFFLINE");
  Text(Status,X+13,Y+32,1.05,White);Text(FString::Printf(TEXT("%.0f rpm"),Engine.RPM),X+13,Y+58,.79,Muted);
  const float P=G->Throttle[Sensor],BW=PW-26,BX=X+13;
  DrawRect(FLinearColor(.16,.25,.28),BX,Y+83,BW,3);DrawRect(C,BX+BW*.5+FMath::Min(0.f,P)*BW*.5,Y+81,FMath::Abs(P)*BW*.5,7);DrawRect(White,BX+BW*.5,Y+78,1,13);
 }
 const auto& Slip=G->Physics.Slip;const auto& Motion=G->Physics.S;float SternGap=1e9;
 for(auto V:DockPhysics::CollisionHull(G->Physics.P)){const auto Q=Motion.Position+DockPhysics::Rotate(V,Motion.Yaw);SternGap=FMath::Min(SternGap,float(Q.X-Slip.Back.MaxX));}
 DrawRect(Ink,W*.5-165,Y,330,96);
 FString Task=G->DockedSeconds>2?TEXT("DOCKED IN SLIP 07"):Motion.Contact?Motion.ContactKind==2?TEXT("CONTACT WITH NEIGHBOR"):TEXT("DOCK CONTACT"):TEXT("BACK INTO SLIP 07");
 Text(Task,W*.5-150,Y+9,.96,G->DockedSeconds>2?Green:Motion.Contact?Orange:White);
 Text(FString::Printf(TEXT("Stern to back dock: %.1f m"),FMath::Max(0.f,SternGap)),W*.5-150,Y+37,.84,White);
 const float Helm=FMath::RadiansToDegrees(Motion.Helm);
 Text(FString::Printf(TEXT("Wheel %s %.0f deg   /   %s"),Helm<-.5?TEXT("LEFT"):Helm>.5?TEXT("RIGHT"):TEXT("CENTER"),FMath::Abs(Helm),G->Running?TEXT("LIVE"):TEXT("PAUSED")),W*.5-150,Y+63,.78,Muted);
 const float BW=FMath::Min(163.f,(W-48-5*8)/6),BY=H-52;
 Button(TEXT("Center"),TEXT("Center wheel [B]"),24,BY,BW);
 Button(TEXT("Reset"),TEXT("Reset approach [R]"),24+(BW+8),BY,BW);
 Button(TEXT("View"),G->View==2?TEXT("Helm view [V]"):TEXT("Outside view [V]"),24+2*(BW+8),BY,BW);
 Button(TEXT("Weather"),G->Conditions==0?TEXT("Calm water [W]"):G->Conditions==1?TEXT("Crosswind [W]"):TEXT("Wind + current [W]"),24+3*(BW+8),BY,BW);
 Button(TEXT("Calibrate"),TEXT("Calibrate [N]"),24+4*(BW+8),BY,BW);
 Button(TEXT("Swap"),TEXT("Swap engines [X]"),24+5*(BW+8),BY,BW);
 if(W>=1150){
  const float MX=W-240,MY=110,MW=216,MH=250,CX=MX+MW*.5,CY=MY+153,Scale=7;
  DrawRect(Ink,MX,MY,MW,MH);Text(TEXT("SLIP PLAN"),MX+13,MY+10,.83,White);
  auto Map=[&](DockPhysics::Vec V){return FVector2D(CX+float(V.Y)*Scale,CY-float(V.X)*Scale);};
  auto Rectangle=[&](const DockPhysics::Dock& D){auto A=Map({D.MinX,D.MinY}),B=Map({D.MaxX,D.MaxY});DrawRect(FLinearColor(.53,.42,.27),A.X,B.Y,B.X-A.X,A.Y-B.Y);};
  Rectangle(Slip.Back);for(auto D:Slip.Fingers)Rectangle(D);
  auto Shape=[&](DockPhysics::Vec Position,double Yaw,FLinearColor C){const auto Hull=DockPhysics::CollisionHull(G->Physics.P);for(int I=0;I<11;I++){auto A=Map(Position+DockPhysics::Rotate(Hull[I],Yaw)),B=Map(Position+DockPhysics::Rotate(Hull[(I+1)%11],Yaw));if(A.X>=MX&&A.X<=MX+MW&&A.Y>=MY+30&&A.Y<=MY+MH&&B.X>=MX&&B.X<=MX+MW&&B.Y>=MY+30&&B.Y<=MY+MH)DrawLine(A.X,A.Y,B.X,B.Y,C,2);}};
  for(auto N:Slip.Neighbors)Shape(N,0,Muted);Shape(Motion.Position,Motion.Yaw,White);
  auto Bow=Map(Motion.Position+DockPhysics::Rotate({G->Physics.P.Length*.52,0},Motion.Yaw));if(Bow.Y>MY+30&&Bow.Y<MY+MH&&Bow.X>MX&&Bow.X<MX+MW)DrawRect(Orange,Bow.X-2,Bow.Y-2,4,4);
  auto Target=Map(Slip.Target);DrawLine(Target.X-4,Target.Y,Target.X+4,Target.Y,Green,2);DrawLine(Target.X,Target.Y-4,Target.X,Target.Y+4,Green,2);
 }
}

void AOpenWaterHUD::EndPlay(const EEndPlayReason::Type Reason){if(Controls.IsValid()){if(GetWorld()&&GetWorld()->GetGameViewport())GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Controls.ToSharedRef());Controls.Reset();}Super::EndPlay(Reason);}
