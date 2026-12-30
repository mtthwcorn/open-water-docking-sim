#pragma once
#include "CoreMinimal.h"
struct FDockCameraFrame { TArray<uint8> Pixels; int32 Width=0,Height=0; uint64 Sequence=0; double Timestamp=0; };
void StartDockCamera();
void StopDockCamera();
bool ReadDockCameraFrame(uint64 After,FDockCameraFrame& Out);
FString DockCameraStatus();
