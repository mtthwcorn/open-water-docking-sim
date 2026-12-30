#include "DockGame.h"
#include "DockCamera.h"
#include "HAL/FileManager.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "IImageWrapperModule.h"
#include "IImageWrapper.h"
#include "Async/Async.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
#include "Math/RotationMatrix.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "String/LexFromString.h"
static const int CaptureOrder[5]={2,3,4,1,0};
static const TCHAR* StopNames[5]={TEXT("FULL REVERSE"),TEXT("REVERSE IDLE - first reverse detent"),TEXT("NEUTRAL"),TEXT("FORWARD IDLE - first forward detent"),TEXT("FULL FORWARD")};
ADockGameMode::ADockGameMode(){PrimaryActorTick.bCanEverTick=true;DefaultPawnClass=nullptr;HUDClass=ADockHUD::StaticClass();for(auto& Side:Stops)for(auto& Point:Side)Point=FVector2D::ZeroVector;}
static UProceduralMeshComponent* Box(UWorld* World,AActor* Owner,FVector Location,FVector Size,FLinearColor Color){
 auto* M=NewObject<UProceduralMeshComponent>(Owner);Owner->AddInstanceComponent(M);if(Owner->GetRootComponent())M->SetupAttachment(Owner->GetRootComponent());else Owner->SetRootComponent(M);M->RegisterComponent();M->SetRelativeLocation(Location);
 TArray<FVector> V={FVector(-1,-1,-1),FVector(1,-1,-1),FVector(1,1,-1),FVector(-1,1,-1),FVector(-1,-1,1),FVector(1,-1,1),FVector(1,1,1),FVector(-1,1,1)};for(auto& P:V)P*=Size*.5;
 TArray<int32> T={0,2,1,0,3,2,4,5,6,4,6,7,0,1,5,0,5,4,1,2,6,1,6,5,2,3,7,2,7,6,3,0,4,3,4,7};TArray<FLinearColor> C;C.Init(Color,8);
 M->CreateMeshSection_LinearColor(0,V,T,TArray<FVector>(),TArray<FVector2D>(),C,TArray<FProcMeshTangent>(),false);
 M->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial")));return M;
}
void ADockGameMode::CreateHarbor(){
 auto* Sea=GetWorld()->SpawnActor<AActor>();Box(GetWorld(),Sea,FVector(0,0,-55),FVector(20000,20000,30),FLinearColor(.08,.32,.38));
 auto* Dock=GetWorld()->SpawnActor<AActor>();Box(GetWorld(),Dock,FVector(0,1850,0),FVector(2800,500,80),FLinearColor(.52,.38,.22));
 for(int i=-12;i<=12;i+=3){auto* P=GetWorld()->SpawnActor<AActor>();Box(GetWorld(),P,FVector(i*100,1605,35),FVector(22,30,90),FLinearColor(.22,.3,.29));}
 for(int i=-4;i<=4;i++){auto* Target=GetWorld()->SpawnActor<AActor>();Box(GetWorld(),Target,FVector(i*100,1200,-25),FVector(45,8,4),FLinearColor(.6,.9,.68));auto* Target2=GetWorld()->SpawnActor<AActor>();Box(GetWorld(),Target2,FVector(i*100,1500,-25),FVector(45,8,4),FLinearColor(.6,.9,.68));}
 Boat=GetWorld()->SpawnActor<AActor>();Box(GetWorld(),Boat,FVector::ZeroVector,FVector(780,270,70),FLinearColor(.92,.93,.86));Box(GetWorld(),Boat,FVector(20,0,65),FVector(350,190,60),FLinearColor(.44,.62,.65));Box(GetWorld(),Boat,FVector(170,0,110),FVector(35,170,60),FLinearColor(.13,.23,.29));
 Box(GetWorld(),Boat,FVector(-410,-85,5),FVector(75,55,70),FLinearColor(.7,.25,.18));Box(GetWorld(),Boat,FVector(-410,85,5),FVector(75,55,70),FLinearColor(.12,.52,.37));
 auto* Cam=GetWorld()->SpawnActor<ACameraActor>();Cam->SetActorLocation(FVector(0,-850,4800));Cam->SetActorRotation(FRotator(-90,0,0));Cam->GetCameraComponent()->SetProjectionMode(ECameraProjectionMode::Orthographic);Cam->GetCameraComponent()->SetOrthoWidth(6000);Cam->GetCameraComponent()->bConstrainAspectRatio=false;
 if(auto* PC=GetWorld()->GetFirstPlayerController()){PC->SetViewTarget(Cam);PC->bShowMouseCursor=true;PC->bEnableClickEvents=true;PC->SetInputMode(FInputModeGameAndUI());}
}
void ADockGameMode::BeginPlay(){Super::BeginPlay();CreateHarbor();StartDockCamera();
 FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
 Instruction=TEXT("Keep both handles in neutral. Select LEFT dots, click its middle dot, then select RIGHT dots and click its middle dot.");
 LoadSession();
}
void ADockGameMode::SaveSession(){
 FString Text=FString::Printf(TEXT("1 %d %d %d %d %d\n"),ImageW,ImageH,LearnStep,bReady,bSwap);
 for(const auto& A:TrackHistory.Anchors)Text+=FString::Printf(TEXT("%d %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n"),A.Visible,A.Center.X,A.Center.Y,A.Axis.X,A.Axis.Y,A.Length,A.Width,A.Area,A.Confidence);
 for(const auto& Side:Stops){for(const auto& Point:Side)Text+=FString::Printf(TEXT("%.6f %.6f "),Point.X,Point.Y);Text+=TEXT("\n");}
 FFileHelper::SaveStringToFile(Text,*(FPaths::ProjectSavedDir()/TEXT("DotSession.txt")));
}
bool ADockGameMode::LoadSession(){
 FString Text;if(!FFileHelper::LoadFileToString(Text,*(FPaths::ProjectSavedDir()/TEXT("DotSession.txt"))))return false;
 TArray<FString> Words;Text.ParseIntoArrayWS(Words);if(Words.Num()!=44)return false;
 TArray<double> V;for(const auto& Word:Words){double N;if(!LexTryParseString(N,*Word)||!FMath::IsFinite(N)||FMath::Abs(N)>100000)return false;V.Add(N);}
 if(V[0]!=1||V[1]<16||V[1]>1920||V[2]<16||V[2]>1920||V[3]<-1||V[3]>4||V[3]!=FMath::FloorToDouble(V[3])||(V[4]!=0&&V[4]!=1)||(V[5]!=0&&V[5]!=1))return false;
 FDockDetection Saved;int K=6;
 for(auto& A:Saved.Anchors){if(V[K]!=0&&V[K]!=1)return false;A.Visible=V[K++]!=0;A.Center=FVector2D(V[K],V[K+1]);K+=2;A.Axis=FVector2D(V[K],V[K+1]);K+=2;A.Length=V[K++];A.Width=V[K++];A.Area=V[K++];A.Confidence=V[K++];if(A.Visible&&(A.Center.X<0||A.Center.X>=V[1]||A.Center.Y<0||A.Center.Y>=V[2]||A.Length<=0||A.Width<=0||A.Area<=0||FMath::Abs(A.Axis.Size()-1)>.05))return false;}
 Saved.HasAnchors=Saved.Anchors[0].Visible&&Saved.Anchors[1].Visible;
 if((V[4]||V[3]>0)&&!Saved.HasAnchors)return false;
 if(V[4]&&V[3]!=-1)return false;
 for(int J=24;J<44;J+=2)if(V[J]<0||V[J]>=V[1]||V[J+1]<0||V[J+1]>=V[2])return false;
 ImageW=V[1];ImageH=V[2];LearnStep=V[3];bReady=V[4]!=0;bSwap=V[5]!=0;TrackHistory=Saved;Detection=Saved;
 for(auto& Side:Stops)for(auto& Point:Side){Point=FVector2D(V[K],V[K+1]);K+=2;}
 if(LearnStep>=0)Instruction=FString::Printf(TEXT("Continue setup: BOTH levers to %s. Hands clear; press Space."),StopNames[CaptureOrder[LearnStep]]);
 else if(bReady)Instruction=TEXT("Saved positions loaded. Check both outlines and return BOTH levers to neutral before starting. Reteach if the camera or base moved.");
 return true;
}
void ADockGameMode::PickDots(FVector2D Point){
 if(PickSide<0||DiagnosticPixels.Num()!=ImageW*ImageH*4||FPlatformTime::Seconds()-LastFrame>.6)return;
 const auto Found=SelectDockDots(DiagnosticPixels,ImageW,ImageH,Point);
 if(!Found.Visible){Instruction=TEXT("No clear row of three dots there. Keep all three visible and click the middle dot.");return;}
 const int Other=1-PickSide;
 if(TrackHistory.Anchors[Other].Visible&&FVector2D::Distance(Found.Center,TrackHistory.Anchors[Other].Center)<ImageW*.04){Instruction=TEXT("That is the already selected handle. Click the other handle's middle dot.");return;}
 AnalysisEpoch++;TrackHistory.Anchors[PickSide]=Found;TrackHistory.Handles[PickSide]=Found;
 TrackHistory.HasAnchors=TrackHistory.Anchors[0].Visible&&TrackHistory.Anchors[1].Visible;
 TrackHistory.Valid=false;Detection=TrackHistory;PickSide=-1;StableFrames=0;
 Instruction=TrackHistory.HasAnchors?TEXT("Both handles identified. Check movement with Record tracking test before teaching gear positions."):TEXT("Now select the other handle while both remain in neutral.");
 SaveSession();
}
void ADockGameMode::RecordFrame(const TArray<uint8>& Pixels){
 const double Now=FPlatformTime::Seconds();if(RecordUntil<=0)return;
 if(Now>RecordUntil){RecordUntil=0;FFileHelper::SaveStringToFile(RecordCSV,*(RecordDir/TEXT("tracking.csv")));Instruction=TEXT("Tracking recording saved locally. Review tracking before teaching positions.");return;}
 if(Now-LastRecorded<.2)return;
 LastRecorded=Now;const int Index=RecordIndex++;
 RecordCSV+=FString::Printf(TEXT("%d,%.3f,%d,%.2f,%.2f,%d,%.2f,%.2f\n"),Index,Now-RecordStart,Detection.Handles[0].Visible,Detection.Handles[0].Center.X,Detection.Handles[0].Center.Y,Detection.Handles[1].Visible,Detection.Handles[1].Center.X,Detection.Handles[1].Center.Y);
 FFileHelper::SaveStringToFile(RecordCSV,*(RecordDir/TEXT("tracking.csv")));
 const FString File=RecordDir/FString::Printf(TEXT("%04d.jpg"),Index);const int W=ImageW,H=ImageH;
 Async(EAsyncExecution::ThreadPool,[Pixels,W,H,File](){auto& Module=FModuleManager::GetModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));auto Wrapper=Module.CreateImageWrapper(EImageFormat::JPEG);if(Wrapper->SetRaw(Pixels.GetData(),Pixels.Num(),W,H,ERGBFormat::BGRA,8))FFileHelper::SaveArrayToFile(Wrapper->GetCompressed(95),*File);});
}
void ADockGameMode::EndPlay(const EEndPlayReason::Type Reason){SaveSession();StopDockCamera();Super::EndPlay(Reason);}
void ADockGameMode::RequestFrame(){
 bBusy=true;TWeakObjectPtr<ADockGameMode> Weak(this);auto Request=FHttpModule::Get().CreateRequest();Request->SetURL(TEXT("http://127.0.0.1:8765/frame.jpg"));Request->SetVerb(TEXT("GET"));Request->SetTimeout(2);
 Request->OnProcessRequestComplete().BindLambda([Weak](FHttpRequestPtr Req,FHttpResponsePtr Response,bool Success){
  if(!Weak.IsValid())return;
  if(!Success||!Response.IsValid()||Response->GetResponseCode()!=200){Weak->bBusy=false;return;}
  const double Seq=FCString::Atod(*Response->GetHeader(TEXT("X-Frame-Sequence")));if(Seq==Weak->LastSeq){Weak->bBusy=false;return;}Weak->LastSeq=Seq;
  TArray<uint8> Bytes=Response->GetContent();const FDockDetection Previous=Weak->TrackHistory;const uint32 Epoch=Weak->AnalysisEpoch;
  Async(EAsyncExecution::ThreadPool,[Weak,Bytes=MoveTemp(Bytes),Previous,Epoch]()mutable{
   auto& Module=FModuleManager::GetModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));auto Wrapper=Module.CreateImageWrapper(EImageFormat::JPEG);TArray64<uint8> Raw;
   if(!Wrapper->SetCompressed(Bytes.GetData(),Bytes.Num())||Wrapper->GetWidth()>1920||Wrapper->GetHeight()>1920||!Wrapper->GetRaw(ERGBFormat::BGRA,8,Raw)){AsyncTask(ENamedThreads::GameThread,[Weak](){if(Weak.IsValid())Weak->bBusy=false;});return;}
   const int W=Wrapper->GetWidth(),H=Wrapper->GetHeight();TArray<uint8> Pixels;Pixels.Append(Raw.GetData(),Raw.Num());const double AnalysisStart=FPlatformTime::Seconds();auto Result=DetectDockDots(Pixels,W,H,Previous);if(FPlatformTime::Seconds()-AnalysisStart>.3)UE_LOG(LogTemp,Display,TEXT("Dock analysis took %.3f s"),FPlatformTime::Seconds()-AnalysisStart);
   AsyncTask(ENamedThreads::GameThread,[Weak,Pixels=MoveTemp(Pixels),W,H,Result,Epoch]()mutable{if(Weak.IsValid()){if(Epoch==Weak->AnalysisEpoch)Weak->AcceptFrame(MoveTemp(Pixels),W,H,Result);Weak->bBusy=false;}});
  });
 });if(!Request->ProcessRequest())bBusy=false;
}
void ADockGameMode::AcceptFrame(TArray<uint8> Pixels,int32 W,int32 H,FDockDetection Result){
 if(W!=ImageW||H!=ImageH){bReady=false;bRunning=false;LearnStep=-1;TrackHistory=FDockDetection();Result=FDockDetection();}ImageW=W;ImageH=H;LastFrame=FPlatformTime::Seconds();
 const FDockDetection Old=Detection;Detection=Result;Status=Result.Message;if(Result.Valid){TrackHistory=Result;LastTracked=LastFrame;}else if(TrackHistory.Valid){for(int side=0;side<2;side++)if(Result.Handles[side].Visible)TrackHistory.Handles[side]=Result.Handles[side];}
 if(Old.Valid!=Result.Valid)UE_LOG(LogTemp,Display,TEXT("Dock analyzer: %s (left %.1f,%.1f; right %.1f,%.1f)"),*Result.Message,Result.Handles[0].Center.X,Result.Handles[0].Center.Y,Result.Handles[1].Center.X,Result.Handles[1].Center.Y);
 if(Result.Valid){bool Stable=Old.Valid;for(int i=0;i<2;i++)Stable&=FVector2D::Distance(Old.Handles[i].Center,Result.Handles[i].Center)<4;StableFrames=Stable?StableFrames+1:0;}else{StableFrames=0;bRunning=false;Gear[0]=Gear[1]=0;Power[0]=Power[1]=0;}
 if(!CameraTexture||CameraTexture->GetSizeX()!=W||CameraTexture->GetSizeY()!=H){CameraTexture=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8);CameraTexture->SRGB=true;CameraTexture->UpdateResource();}
 auto* Region=new FUpdateTextureRegion2D(0,0,0,0,W,H);auto* Data=new uint8[Pixels.Num()];FMemory::Memcpy(Data,Pixels.GetData(),Pixels.Num());CameraTexture->UpdateTextureRegions(0,1,Region,W*4,4,Data,[](uint8* P,const FUpdateTextureRegion2D* R){delete[] P;delete R;});
 RecordFrame(Pixels);
 DiagnosticPixels=MoveTemp(Pixels);
 UpdateInputs();
}
void ADockGameMode::UpdateInputs(){
 if(!bReady||!Detection.Valid)return;
 const float Values[5]={-1,-.16,0,.16,1};
 for(int side=0;side<2;side++){
  float Best=MAX_flt,Q=0;for(int k=0;k<4;k++){const auto A=Stops[side][k],D=Stops[side][k+1]-A;const float T=FMath::Clamp(FVector2D::DotProduct(Detection.Handles[side].Center-A,D)/FMath::Max(1.,D.SizeSquared()),0.,1.);const float Distance=FVector2D::Distance(Detection.Handles[side].Center,A+D*T);if(Distance<Best){Best=Distance;Q=FMath::Lerp(Values[k],Values[k+1],T);}}
  if(Best>ImageW*.07){bRunning=false;Status=TEXT("Handle outside taught travel - tracking paused");return;}
  Lever[side]=FMath::Lerp(Lever[side],Q,.5f);const float Abs=FMath::Abs(Lever[side]),Threshold=Gear[side]==FMath::Sign(Lever[side])?.065f:.09f;Gear[side]=Abs<Threshold?0:(Lever[side]>0?1:-1);Power[side]=Gear[side]?FMath::Clamp((Abs-.16f)/.84f,0.f,1.f):0;
 }
}
void ADockGameMode::CaptureReference(){
 if(!Detection.Valid||StableFrames<4||FPlatformTime::Seconds()-LastFrame>.6){Instruction=TEXT("Keep all SIX dots visible and still, then capture again.");return;}
 const int Index=CaptureOrder[LearnStep];for(int i=0;i<2;i++)Stops[i][Index]=Detection.Handles[i].Center;LearnStep++;
 if(LearnStep==5){
  for(int side=0;side<2;side++)for(int k=0;k<4;k++)if(FVector2D::Distance(Stops[side][k],Stops[side][k+1])<6){LearnStep=-1;bReady=false;Instruction=TEXT("Two stops looked identical. Move the phone closer and teach again.");return;}
  LearnStep=-1;bReady=true;Instruction=TEXT("Positions learned. Return BOTH levers to neutral, then start practice.");Lever[0]=Lever[1]=0;
 }else Instruction=FString::Printf(TEXT("Move BOTH levers to %s. Hands clear; click Capture or press Space."),StopNames[CaptureOrder[LearnStep]]);
 SaveSession();
}
void ADockGameMode::Action(FName Name){
 if(Name==TEXT("PickLeft")||Name==TEXT("PickRight")){PickSide=Name==TEXT("PickLeft")?0:1;bRunning=false;bReady=false;LearnStep=-1;Instruction=FString::Printf(TEXT("BOTH neutral: point at the MIDDLE DOT on the %s handle and press Enter."),PickSide==0?TEXT("LEFT"):TEXT("RIGHT"));}
 if(Name==TEXT("Record")){bRunning=false;if(RecordUntil>0){RecordUntil=0;Instruction=TEXT("Tracking recording stopped and saved locally.");}else{RecordStart=FPlatformTime::Seconds();RecordUntil=RecordStart+60;LastRecorded=0;RecordIndex=0;RecordCSV=TEXT("frame,seconds,left_visible,left_x,left_y,right_visible,right_x,right_y\n");RecordDir=FPaths::ProjectSavedDir()/TEXT("DotTests")/FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"));IFileManager::Get().MakeDirectory(*RecordDir,true);Instruction=TEXT("Recording up to 60 seconds locally. Move one handle at a time, then clear your hand.");}}

 if(Name==TEXT("Teach")){bRunning=false;bReady=false;LearnStep=0;Instruction=TEXT("Move BOTH levers to NEUTRAL. Hands clear; click Capture or press Space.");}
 if(Name==TEXT("Capture")&&LearnStep>=0)CaptureReference();
 if(Name==TEXT("Run")){if(bRunning)bRunning=false;else if(bReady&&Detection.Valid&&FPlatformTime::Seconds()-LastFrame<.6&&Gear[0]==0&&Gear[1]==0)bRunning=true;else Instruction=TEXT("Teach positions, verify tracking, and put BOTH levers in neutral first.");}
 if(Name==TEXT("Reset")){bRunning=false;Position=FVector2D(-700,-800);Velocity=FVector2D::ZeroVector;Yaw=YawRate=0;Engine[0]=Engine[1]=0;}
 if(Name==TEXT("Find")){AnalysisEpoch++;Detection=FDockDetection();TrackHistory=FDockDetection();StableFrames=0;bRunning=false;bReady=false;LearnStep=-1;Instruction=TEXT("Put both handles in neutral and select each three-dot pattern again.");}
 if(Name==TEXT("Swap")){bSwap=!bSwap;bRunning=false;}
 if(Name==TEXT("Teach")||Name==TEXT("Find")||Name==TEXT("PickLeft")||Name==TEXT("PickRight")||Name==TEXT("Swap"))SaveSession();
}
void ADockGameMode::Tick(float Dt){
 Super::Tick(Dt);const double Now=FPlatformTime::Seconds();if(!bBusy&&Now-LastPoll>.08){
  LastPoll=Now;FDockCameraFrame Frame;
  if(ReadDockCameraFrame(NativeSequence,Frame)){
   NativeSequence=Frame.Sequence;
   if(!bNativeCamera){bNativeCamera=true;if(LastFrame>0){TrackHistory=FDockDetection();Detection=FDockDetection();bReady=false;LearnStep=-1;}}
   bBusy=true;TWeakObjectPtr<ADockGameMode> Weak(this);const FDockDetection Previous=TrackHistory;const uint32 Epoch=AnalysisEpoch;
   Async(EAsyncExecution::ThreadPool,[Weak,Frame=MoveTemp(Frame),Previous,Epoch]()mutable{
    auto Result=DetectDockDots(Frame.Pixels,Frame.Width,Frame.Height,Previous);
    AsyncTask(ENamedThreads::GameThread,[Weak,Frame=MoveTemp(Frame),Result,Epoch]()mutable{
     if(Weak.IsValid()){if(Epoch==Weak->AnalysisEpoch&&FPlatformTime::Seconds()-Frame.Timestamp<.6)Weak->AcceptFrame(MoveTemp(Frame.Pixels),Frame.Width,Frame.Height,Result);Weak->bBusy=false;}
    });
   });
  }else if(!bNativeCamera)RequestFrame();
 }
 if(Now-LastTracked>.3&&bRunning){bRunning=false;Gear[0]=Gear[1]=0;Power[0]=Power[1]=0;}
 if(Now-LastFrame>.65){bRunning=false;Gear[0]=Gear[1]=0;Power[0]=Power[1]=0;Status=bNativeCamera?TEXT("Waiting for the iPhone Desk View camera"):DockCameraStatus();}
 if(auto* PC=GetWorld()->GetFirstPlayerController()){
  if(PC->WasInputKeyJustPressed(EKeys::D)&&DiagnosticPixels.Num()>0){
   const FString Stem=FPaths::ProjectSavedDir()/TEXT("marker-diagnostic");
   FFileHelper::SaveArrayToFile(DiagnosticPixels,*(Stem+TEXT(".bgra")));
   FFileHelper::SaveStringToFile(FString::Printf(TEXT("%d %d\nleft anchor %.1f %.1f area %.0f\nright anchor %.1f %.1f area %.0f\n%s"),ImageW,ImageH,TrackHistory.Anchors[0].Center.X,TrackHistory.Anchors[0].Center.Y,TrackHistory.Anchors[0].Area,TrackHistory.Anchors[1].Center.X,TrackHistory.Anchors[1].Center.Y,TrackHistory.Anchors[1].Area,*Status),*(Stem+TEXT(".txt")));
  }
  if(PC->WasInputKeyJustPressed(EKeys::T))Action(TEXT("Record"));
  if(PC->WasInputKeyJustPressed(EKeys::One))Action(TEXT("PickLeft"));
  if(PC->WasInputKeyJustPressed(EKeys::Two))Action(TEXT("PickRight"));
  if(PickSide>=0&&(PC->WasInputKeyJustPressed(EKeys::Enter)||PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))){
   float MX,MY;int32 VW,VH;PC->GetViewportSize(VW,VH);
   const float Width=FMath::Min(540.f,VW*.43f)-44;
   if(PC->GetMousePosition(MX,MY)&&MX>=22&&MX<=22+Width&&MY>=80&&MY<=80+Width*ImageH/ImageW)PickDots(FVector2D((MX-22)/Width*ImageW,(MY-80)/Width*ImageW));
  }
  if(PC->WasInputKeyJustPressed(EKeys::SpaceBar))Action(LearnStep>=0?TEXT("Capture"):TEXT("Run"));if(PC->WasInputKeyJustPressed(EKeys::C))Action(TEXT("Teach"));if(PC->WasInputKeyJustPressed(EKeys::R))Action(TEXT("Reset"));Steer=PC->IsInputKeyDown(EKeys::Right)?25:PC->IsInputKeyDown(EKeys::Left)?-25:0;
 }
 Dt=FMath::Min(Dt,.05f);
 if(bRunning){
  float Force[2];for(int i=0;i<2;i++){const int S=bSwap?1-i:i;const float Target=Gear[S]*(.16f+.84f*Power[S]);Engine[i]=FMath::Lerp(Engine[i],Target,1-FMath::Exp(-Dt/.4f));Force[i]=Engine[i]*1600*(Engine[i]<0?.7f:1.f);}
  const float A=FMath::DegreesToRadians(Steer),Forward=(Force[0]+Force[1])*FMath::Cos(A),Side=-(Force[0]+Force[1])*FMath::Sin(A);
  FVector2D F(FMath::Cos(Yaw),FMath::Sin(Yaw)),Right(-FMath::Sin(Yaw),FMath::Cos(Yaw));const float U=FVector2D::DotProduct(Velocity,F),V=FVector2D::DotProduct(Velocity,Right);
  Velocity+=(F*(Forward-450*U-380*U*FMath::Abs(U))+Right*(Side-1800*V-1600*V*FMath::Abs(V)))/3200*Dt;
  YawRate+=(-3.2f*Side+.8f*FMath::Cos(A)*(Force[0]-Force[1])-10000*YawRate-12000*YawRate*FMath::Abs(YawRate))/22000*Dt;
  Position+=Velocity*Dt*100;Yaw+=YawRate*Dt;
  const float Extent=FMath::Abs(FMath::Sin(Yaw))*390+FMath::Abs(FMath::Cos(Yaw))*135;Clearance=(1600-Position.Y-Extent)/100;
  if(Clearance<=0&&FMath::Abs(Position.X)<1800){bRunning=false;Instruction=TEXT("Dock contact. Reset the boat to try again.");}
 }
 Speed=Velocity.Size()*1.94384;Heading=FMath::Fmod(FMath::RadiansToDegrees(Yaw)+3600,360.f);if(Boat){Boat->SetActorLocation(FVector(Position.X,Position.Y,0));Boat->SetActorRotation(FRotator(0,FMath::RadiansToDegrees(Yaw),0));}
}
void ADockHUD::DrawHUD(){
 Super::DrawHUD();auto* G=Cast<ADockGameMode>(GetWorld()->GetAuthGameMode());if(!G||!Canvas)return;const float W=Canvas->SizeX,H=Canvas->SizeY,Panel=FMath::Min(540.f,W*.43f),Pad=22,ImageWidth=Panel-44,ImageHeight=ImageWidth*G->ImageH/G->ImageW;
 DrawRect(FLinearColor(.025,.065,.08,.96),0,0,Panel,H);DrawText(TEXT("DOCKCAM / UNREAL"),FColor(191,229,219),Pad,18,nullptr,1.2f);DrawText(G->bNativeCamera?TEXT("IPHONE / REFLECTIVE DOT TRACKING"):TEXT("LOCAL CAMERA / REFLECTIVE DOT TRACKING"),FColor::White,Pad,48,nullptr,.8f);
 if(G->CameraTexture)DrawTexture(G->CameraTexture,Pad,80,ImageWidth,ImageHeight,0,0,1,1,FLinearColor::White,BLEND_Opaque);else DrawText(TEXT("Connect the Desk View camera bridge"),FColor::White,Pad,110,nullptr,.8f);
 if(FPlatformTime::Seconds()-G->LastFrame<.65){for(int i=0;i<2;i++){if(!G->Detection.Handles[i].Visible)continue;const auto& V=G->Detection.Handles[i];const FLinearColor Color=i==0?FLinearColor(1,.42,.28):FLinearColor(.3,1,.72);for(int k=0;k<4;k++){auto A=V.Corners[k],B=V.Corners[(k+1)%4];DrawLine(Pad+A.X/G->ImageW*ImageWidth,80+A.Y/G->ImageH*ImageHeight,Pad+B.X/G->ImageW*ImageWidth,80+B.Y/G->ImageH*ImageHeight,Color,2);}for(int k=0;k<3;k++){const auto P=V.Dots[k];const float X=Pad+P.X/G->ImageW*ImageWidth,YD=80+P.Y/G->ImageH*ImageHeight;DrawLine(X-4,YD,X+4,YD,Color,2);DrawLine(X,YD-4,X,YD+4,Color,2);}DrawText(i==0?TEXT("LEFT"):TEXT("RIGHT"),Color.ToFColor(true),Pad+V.Center.X/G->ImageW*ImageWidth,80+V.Center.Y/G->ImageH*ImageHeight,nullptr,.85f);}}
 if(G->PickSide>=0)AddHitBox(FVector2D(Pad,80),FVector2D(ImageWidth,ImageHeight),TEXT("DotTarget"),true);
 float Y=95+ImageHeight;DrawText(G->Status.Left(62),FColor(214,227,222),Pad,Y,nullptr,.75f);Y+=27;
 for(int i=0;i<2;i++){const FString Value=!G->TrackHistory.Anchors[i].Visible?TEXT("SELECT DOTS"):!G->Detection.Handles[i].Visible?TEXT("DOTS LOST - PAUSED"):!G->bReady?(G->Detection.Handles[i].Visible?FString::Printf(TEXT("TRACKED  x %.0f  y %.0f"),G->Detection.Handles[i].Center.X,G->Detection.Handles[i].Center.Y):TEXT("SEARCHING")):G->Gear[i]==0?TEXT("NEUTRAL"):FString::Printf(TEXT("%s  %d%%"),G->Gear[i]>0?TEXT("FORWARD"):TEXT("REVERSE"),FMath::RoundToInt(G->Power[i]*100));DrawText(FString::Printf(TEXT("%s: %s"),i==0?TEXT("LEFT"):TEXT("RIGHT"),*Value),FColor::White,Pad,Y,nullptr,1.f);Y+=28;}
 auto Button=[&](const TCHAR* Id,const FString& Label,float X,float YY,float BW){DrawRect(FLinearColor(.08,.28,.27,1),X,YY,BW,33);DrawText(Label,FColor::White,X+9,YY+8,nullptr,.8f);AddHitBox(FVector2D(X,YY),FVector2D(BW,33),FName(Id),true);};
 Button(TEXT("PickLeft"),TEXT("1. Select LEFT dots"),Pad,Y,(Panel-54)/2);Button(TEXT("PickRight"),TEXT("2. Select RIGHT dots"),Pad+(Panel-54)/2+10,Y,(Panel-54)/2);Y+=43;
 Button(TEXT("Record"),G->RecordUntil>0?FString::Printf(TEXT("Recording %ds left / T to stop"),FMath::CeilToInt(G->RecordUntil-FPlatformTime::Seconds())):TEXT("Record tracking test / T"),Pad,Y,Panel-44);Y+=43;
 Button(TEXT("Teach"),TEXT("Teach gear positions"),Pad,Y,180);Button(TEXT("Find"),TEXT("Clear selection"),Pad+190,Y,Panel-Pad*2-190);Y+=43;
 if(G->LearnStep>=0)Button(TEXT("Capture"),TEXT("Capture this position / SPACE"),Pad,Y,Panel-44);else Button(TEXT("Run"),G->bRunning?TEXT("Pause practice / SPACE"):TEXT("Start practice / SPACE"),Pad,Y,Panel-44);Y+=43;
 Button(TEXT("Reset"),TEXT("Reset boat"),Pad,Y,140);Button(TEXT("Swap"),G->bSwap?TEXT("Engine order: swapped"):TEXT("Engine order: left = port"),Pad+150,Y,Panel-44-150);Y+=48;
 FString Text=G->Instruction;while(Text.Len()>0){int Count=FMath::Min(60,Text.Len());if(Count<Text.Len()){int Split;if(Text.Left(Count).FindLastChar(TEXT(' '),Split)&&Split>0)Count=Split;}DrawText(Text.Left(Count),FColor(227,222,192),Pad,Y,nullptr,.75f);Text=Text.Mid(Count).TrimStart();Y+=18;}
 DrawRect(FLinearColor(.03,.08,.1,.85),Panel+20,20,W-Panel-40,64);DrawText(FString::Printf(TEXT("%s   |   %.1f kn   |   Heading %03.0f"),G->bRunning?TEXT("LIVE"):TEXT("PAUSED"),G->Speed,G->Heading),FColor::White,Panel+38,35,nullptr,1.1f);
 DrawText(TEXT("Arrow keys: steer  |  C: teach  |  R: reset"),FColor::White,Panel+38,64,nullptr,.75f);
 DrawText(TEXT("Approximate 8 m twin-outboard practice model; not yet tuned to your boat."),FColor::White,Panel+20,H-34,nullptr,.7f);
}
void ADockHUD::NotifyHitBoxClick(FName Name){Super::NotifyHitBoxClick(Name);if(auto* G=Cast<ADockGameMode>(GetWorld()->GetAuthGameMode())){
 // Canvas is only valid while drawing; input callbacks run outside DrawHUD.
 if(Name==TEXT("DotTarget")){float X,Y;auto* PC=GetOwningPlayerController();int32 VW,VH;if(PC&&PC->GetMousePosition(X,Y)){PC->GetViewportSize(VW,VH);const float Width=FMath::Min(540.f,VW*.43f)-44;G->PickDots(FVector2D((X-22)/Width*G->ImageW,(Y-80)/Width*G->ImageW));}}
 else G->Action(Name);}}
