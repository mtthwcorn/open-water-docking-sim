#include "../Source/UnrealDock/ThrottleDetents.h"
#include <cassert>
#include <limits>
#include <cstdio>

int main() {
 using DockThrottle::Evaluate;
 // Different forward/reverse travel, including the minimum supported movement.
 for(const auto FI:{4.f,15.f,35.f})for(const auto RI:{4.f,12.f,31.f}){
  const float FF=FI+65,RF=RI+40;
  for(int Previous:{-1,0,1}){
   auto N=Evaluate(0,FI,FF,RI,RF,Previous);assert(N.Gear==0&&N.Demand==0&&N.Power==0);
   auto F=Evaluate(FI,FI,FF,RI,RF,Previous);assert(F.Gear==1&&F.Power==0&&F.Demand>0);
   auto R=Evaluate(-RI,FI,FF,RI,RF,Previous);assert(R.Gear==-1&&R.Power==0&&R.Demand<0);
   auto FullF=Evaluate(FF,FI,FF,RI,RF,Previous);assert(FullF.Gear==1&&FullF.Power==1&&FullF.Demand==1);
   auto FullR=Evaluate(-RF,FI,FF,RI,RF,Previous);assert(FullR.Gear==-1&&FullR.Power==1&&FullR.Demand==-1);
  }
  for(int Direction:{-1,1}){
   const float Idle=Direction>0?FI:RI,Full=Direction>0?FF:RF;
   float Last=0;
   for(int i=0;i<=100;i++){
    auto P=Evaluate(Direction*(Idle+(Full-Idle)*i/100),FI,FF,RI,RF,Direction);
    assert(P.Gear==Direction&&P.Power>=Last&&P.Power<=1&&std::abs(P.Demand)<=1);Last=P.Power;
   }
   auto Enter=Evaluate(Direction*(Idle-1),FI,FF,RI,RF,0);assert(Enter.Gear==Direction&&Enter.Power==0);
   auto Hold=Evaluate(Direction*(Idle-2),FI,FF,RI,RF,Direction);assert(Hold.Gear==Direction);
   auto StayNeutral=Evaluate(Direction*(Idle-2),FI,FF,RI,RF,0);assert(StayNeutral.Gear==0);
   auto Release=Evaluate(Direction*(Idle-3.1f),FI,FF,RI,RF,Direction);assert(Release.Gear==0);
  }
 }
 assert(Evaluate(10,4,9,4,9,0).Power==1); // Minimum span / clamped over-travel.
 assert(Evaluate(30,15,15,12,65,0).Demand==0); // Reject equal idle/end calibration.
 assert(Evaluate(std::numeric_limits<float>::quiet_NaN(),15,90,12,70,1).Demand==0);
 assert(Evaluate(20,15,std::numeric_limits<float>::infinity(),12,70,1).Demand==0);
 // Actual stuck-session measurements: a repeat detent must remain idle from either approach.
 assert(DockThrottle::AcceptIdleReturn(37.19f,104.93f,43.46f));
 assert(DockThrottle::AcceptIdleReturn(36.87f,95.64f,34.78f));
 for(float A:{37.19f,40.f,43.46f}){
  const auto F=Evaluate(A,37.19f,104.93f,30,90,0,43.46f);
  assert(F.Gear==1&&F.Power==0);
 }
 assert(Evaluate(60,37.19f,104.93f,30,90,0,43.46f).Power>0);
 assert(Evaluate(104.93f,37.19f,104.93f,30,90,0,43.46f).Power==1);
 assert(Evaluate(0,37.19f,104.93f,30,90,1,43.46f).Gear==0);
 assert(!DockThrottle::AcceptIdleReturn(37.19f,104.93f,0));
 assert(!DockThrottle::AcceptIdleReturn(37.19f,104.93f,104.93f));
 assert(!DockThrottle::AcceptIdleReturn(37.19f,104.93f,65));
 assert(!DockThrottle::AcceptIdleReturn(37.19f,104.93f,std::numeric_limits<float>::quiet_NaN()));
 assert(Evaluate(45,37,100,30,90,0,99).Gear==0);
 assert(DockThrottle::AcceptNeutralReturn(35,4.7f));
 assert(!DockThrottle::AcceptNeutralReturn(35,35));
 assert(!DockThrottle::AcceptNeutralReturn(4,4));
 for(int Previous:{-1,0,1})for(float A:{-.5f,0.f,2.f,4.7f,5.f})assert(Evaluate(A,35,100,30,90,Previous,43,4.7f).Gear==0);
 for(float A:{-5.f,-4.7f,-2.f,0.f})assert(Evaluate(A,35,100,30,90,-1,43,-4.7f).Gear==0);
 assert(Evaluate(35,35,100,30,90,0,43,4.7f).Gear==1);
 assert(Evaluate(-30,35,100,30,90,0,43,-4.7f).Gear==-1);
 std::puts("PASS: neutral, idle thrust, full power, asymmetric travel, monotonic power, gear hysteresis, invalid calibration");
}
