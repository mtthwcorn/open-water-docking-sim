#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "DockingPhysics.h"
#include "OpenWaterGame.generated.h"
class UProceduralMeshComponent;
class UMaterialInterface;
class ACameraActor;

UCLASS()
class UNREALDOCK_API AOpenWaterGame : public AGameModeBase {
 GENERATED_BODY()
public:
 AOpenWaterGame();
 virtual void BeginPlay() override;
 virtual void Tick(float DeltaSeconds) override;
 void Action(FName Name);
 bool Live[2]={false,false},Calibrated=false,Running=false,Swap=false;
 int CaptureStep=0,View=0,Gear[2]={0,0};
 int Conditions=0;
 bool LookAft=false;
 float HeadYaw=0,DockedSeconds=0;
 DockPhysics::Simulator Physics;
 float Power[2]={0,0};
 float Throttle[2]={0,0},Engine[2]={0,0},Angle[2]={0,0},Speed=0,Heading=0,Steer=0,Rate=0;
 FVector Gravity[2]={FVector::UpVector,FVector::UpVector};
 FVector Neutral[2]={FVector::UpVector,FVector::UpVector},Axis[2]={FVector::RightVector,FVector::RightVector};
 float ForwardRange[2]={45,45},ReverseRange[2]={45,45};
 float ForwardIdle[2]={15,15},ReverseIdle[2]={15,15};
 float ForwardIdleUpper[2]={15,15};
 float NeutralReturn[2]={0,0};
 FString Message=TEXT("Connecting to your two USB sensors...");
 FVector2D Position=FVector2D::ZeroVector,Velocity=FVector2D::ZeroVector;
 float Yaw=0,YawRate=0;
 double LastData[2]={0,0},LastPoll=0,LastSea=0,LastLog=0;
 bool Busy=false;
 UPROPERTY() AActor* Boat=nullptr;
 UPROPERTY() ACameraActor* Camera=nullptr;
 UPROPERTY() UProceduralMeshComponent* Sea=nullptr;
 UPROPERTY() UProceduralMeshComponent* Wake=nullptr;
 UPROPERTY() UMaterialInterface* HullMaterial=nullptr;
 UPROPERTY() UMaterialInterface* WaterMaterial=nullptr;
 UPROPERTY() TArray<UProceduralMeshComponent*> Motors;
 TArray<FVector> SeaVertices,SeaNormals;
 TArray<FVector2D> SeaUV;
 TArray<FLinearColor> SeaColors;
private:
 void CreateScene();
 void PollSensors();
 void Capture();
 void UpdateSea(float Time);
 bool SaveCalibration();
 bool LoadCalibration();
 void ShowCalibrationStep();
 void CreateDock();
 float SignedAngle(int Side) const;
};

UCLASS()
class UNREALDOCK_API AOpenWaterHUD : public AHUD {
 GENERATED_BODY()
public:
 virtual void DrawHUD() override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
 TSharedPtr<class SHelmControls> Controls;
};
