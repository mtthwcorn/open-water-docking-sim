#include "DockCamera.h"
#include "Misc/ScopeLock.h"
#include "HAL/CriticalSection.h"
#include "Apple/PreAppleSystemHeaders.h"
#define FVector AppleCarbonFVector
#import <AVFoundation/AVFoundation.h>
#import <Accelerate/Accelerate.h>
#undef FVector
#include "Apple/PostAppleSystemHeaders.h"
static FCriticalSection CameraLock;
static FDockCameraFrame LatestCameraFrame;
static FString CameraMessage=TEXT("Connecting directly to iPhone Desk View...");
static AVCaptureSession* DockSession=nil;
static dispatch_queue_t DockQueue=nullptr;
@interface DockCaptureDelegate : NSObject<AVCaptureVideoDataOutputSampleBufferDelegate> { double LastSample; }
@end
@implementation DockCaptureDelegate
- (void)captureOutput:(AVCaptureOutput*)output didOutputSampleBuffer:(CMSampleBufferRef)sample fromConnection:(AVCaptureConnection*)connection {
 const double Now=FPlatformTime::Seconds();if(Now-LastSample<.08)return;LastSample=Now;
 CVPixelBufferRef Buffer=CMSampleBufferGetImageBuffer(sample);if(!Buffer)return;
 CVPixelBufferLockBaseAddress(Buffer,kCVPixelBufferLock_ReadOnly);
 const int SourceW=CVPixelBufferGetWidth(Buffer),SourceH=CVPixelBufferGetHeight(Buffer),W=640,H=FMath::RoundToInt(640.*SourceH/SourceW);
 if(H<100||H>1920){CVPixelBufferUnlockBaseAddress(Buffer,kCVPixelBufferLock_ReadOnly);return;}
 FDockCameraFrame Frame;Frame.Width=W;Frame.Height=H;Frame.Timestamp=Now;Frame.Pixels.SetNumUninitialized(W*H*4);
 vImage_Buffer Source={CVPixelBufferGetBaseAddress(Buffer),(vImagePixelCount)SourceH,(vImagePixelCount)SourceW,CVPixelBufferGetBytesPerRow(Buffer)};
 vImage_Buffer Dest={Frame.Pixels.GetData(),(vImagePixelCount)H,(vImagePixelCount)W,(size_t)W*4};
 const vImage_Error Error=vImageScale_ARGB8888(&Source,&Dest,nullptr,kvImageHighQualityResampling);
 CVPixelBufferUnlockBaseAddress(Buffer,kCVPixelBufferLock_ReadOnly);
 if(Error!=kvImageNoError)return;
 FScopeLock Lock(&CameraLock);Frame.Sequence=LatestCameraFrame.Sequence+1;LatestCameraFrame=MoveTemp(Frame);CameraMessage=TEXT("Direct iPhone Desk View camera");
}
@end
static DockCaptureDelegate* DockDelegate=nil;
static void SetCameraMessage(const TCHAR* Message){FScopeLock Lock(&CameraLock);CameraMessage=Message;}
static void OpenCamera(){
 @autoreleasepool {
  AVCaptureDeviceDiscoverySession* Discovery=[AVCaptureDeviceDiscoverySession discoverySessionWithDeviceTypes:@[AVCaptureDeviceTypeDeskViewCamera] mediaType:AVMediaTypeVideo position:AVCaptureDevicePositionUnspecified];
  AVCaptureDevice* Device=Discovery.devices.firstObject;
  if(!Device){SetCameraMessage(TEXT("No iPhone Desk View camera found; using local window feed"));return;}
  NSError* Error=nil;AVCaptureDeviceInput* Input=[AVCaptureDeviceInput deviceInputWithDevice:Device error:&Error];
  if(!Input){SetCameraMessage(TEXT("Could not open Desk View camera; using local window feed"));return;}
  DockSession=[[AVCaptureSession alloc] init];[DockSession beginConfiguration];
  if([DockSession canSetSessionPreset:AVCaptureSessionPresetHigh])DockSession.sessionPreset=AVCaptureSessionPresetHigh;
  if(![DockSession canAddInput:Input]){[DockSession commitConfiguration];SetCameraMessage(TEXT("Camera is busy; using local window feed"));return;}[DockSession addInput:Input];
  AVCaptureVideoDataOutput* Output=[[AVCaptureVideoDataOutput alloc] init];Output.videoSettings=@{(id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA)};Output.alwaysDiscardsLateVideoFrames=YES;
  DockDelegate=[[DockCaptureDelegate alloc] init];[Output setSampleBufferDelegate:DockDelegate queue:DockQueue];
  if([DockSession canAddOutput:Output])[DockSession addOutput:Output];
  [Output release];[DockSession commitConfiguration];[DockSession startRunning];
 }
}
void StartDockCamera(){
 if(DockQueue)return;DockQueue=dispatch_queue_create("com.unrealdock.camera",DISPATCH_QUEUE_SERIAL);
 const AVAuthorizationStatus State=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
 if(State==AVAuthorizationStatusAuthorized)dispatch_async(DockQueue,^{OpenCamera();});
 else if(State==AVAuthorizationStatusNotDetermined)[AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL Granted){if(Granted)dispatch_async(DockQueue,^{OpenCamera();});else SetCameraMessage(TEXT("Camera access was declined; using local window feed"));}];
 else SetCameraMessage(TEXT("Camera access is unavailable; using local window feed"));
}
void StopDockCamera(){
 if(!DockQueue)return;
 dispatch_async(DockQueue,^{[DockSession stopRunning];[DockSession release];DockSession=nil;[DockDelegate release];DockDelegate=nil;});
}
bool ReadDockCameraFrame(uint64 After,FDockCameraFrame& Out){FScopeLock Lock(&CameraLock);if(LatestCameraFrame.Sequence<=After)return false;Out=LatestCameraFrame;return true;}
FString DockCameraStatus(){FScopeLock Lock(&CameraLock);return CameraMessage;}
