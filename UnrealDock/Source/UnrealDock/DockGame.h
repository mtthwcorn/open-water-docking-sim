#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "DockVision.h"
#include "DockGame.generated.h"
class UTexture2D;
class UProceduralMeshComponent;
UCLASS()
class UNREALDOCK_API ADockGameMode : public AGameModeBase {
 GENERATED_BODY()
public:
 ADockGameMode();
 virtual void BeginPlay() override;
 virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
 virtual void Tick(float DeltaSeconds) override;
 void Action(FName Name);
 void PickDots(FVector2D Point);
 int PickSide=-1;
 double RecordUntil=0,LastRecorded=0,RecordStart=0;
 int RecordIndex=0;
 FString RecordDir,RecordCSV;
 UPROPERTY() UTexture2D* CameraTexture=nullptr;
 FDockDetection Detection,TrackHistory;
 FString Status=TEXT("Waiting for the local Desk View feed");
 FString Instruction=TEXT("Automatic detection starts when Desk View is connected.");
 int32 ImageW=640,ImageH=480,LearnStep=-1,StableFrames=0;
 uint64 NativeSequence=0;
 uint32 AnalysisEpoch=0;
 TArray<uint8> DiagnosticPixels;
 bool bNativeCamera=false;
 bool bReady=false,bRunning=false,bBusy=false,bSwap=false;
 float Lever[2]={0,0},Power[2]={0,0},Engine[2]={0,0};
 int32 Gear[2]={0,0};
 float Speed=0,Heading=0,Clearance=0;
 double LastFrame=0,LastTracked=0,LastPoll=0,LastSeq=-1;
 FVector2D Stops[2][5];
 FVector2D Position=FVector2D(-700,-800),Velocity=FVector2D::ZeroVector;
 float Yaw=0,YawRate=0,Steer=0;
 UPROPERTY() AActor* Boat=nullptr;
private:
 void RequestFrame();
 void AcceptFrame(TArray<uint8> Pixels,int32 W,int32 H,FDockDetection Result);
 void CreateHarbor();
 void CaptureReference();
 void UpdateInputs();
 void RecordFrame(const TArray<uint8>& Pixels);
 void SaveSession();
 bool LoadSession();
};
UCLASS()
class UNREALDOCK_API ADockHUD : public AHUD {
 GENERATED_BODY()
public:
 virtual void DrawHUD() override;
 virtual void NotifyHitBoxClick(FName BoxName) override;
};
