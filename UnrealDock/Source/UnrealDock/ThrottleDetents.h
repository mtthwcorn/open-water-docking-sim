#pragma once
#include <algorithm>
#include <cmath>

// Gear and added throttle are separate: an engaged gear at 0% still has idle thrust.
namespace DockThrottle {
struct Reading { int Gear=0; float Power=0; float Demand=0; };
// Returning to a mechanical click can differ from approaching it from neutral.
// Learn that interval, but reject neutral, the end stop, or a large mounting shift.
inline bool AcceptIdleReturn(float First,float Full,float Returned) {
 if(!std::isfinite(First)||!std::isfinite(Full)||!std::isfinite(Returned)||First<4||Full<First+5)return false;
 const float Tolerance=std::min({12.f,(Full-First)*.25f,First*.4f});
 return Returned>=4&&Returned<=Full-5&&std::abs(Returned-First)<=Tolerance;
}
inline bool AcceptNeutralReturn(float ForwardIdle,float Deviation) {
 return std::isfinite(ForwardIdle)&&std::isfinite(Deviation)&&Deviation>=0&&Deviation<=std::min(8.f,ForwardIdle*.3f);
}
inline Reading Evaluate(float Angle,float ForwardIdle,float ForwardFull,float ReverseIdle,float ReverseFull,int PreviousGear,float ForwardIdleUpper=-1,float NeutralReturn=0) {
 if(ForwardIdleUpper==-1)ForwardIdleUpper=ForwardIdle;
 if(!std::isfinite(Angle)||!std::isfinite(ForwardIdle)||!std::isfinite(ForwardFull)||
    !std::isfinite(ReverseIdle)||!std::isfinite(ReverseFull)||ForwardIdle<4||ReverseIdle<4||
    !std::isfinite(NeutralReturn)||!std::isfinite(ForwardIdleUpper)||ForwardIdleUpper<ForwardIdle||
    ForwardFull<ForwardIdleUpper+5||ReverseFull<ReverseIdle+5)return {};
 if(Angle>=std::min(0.f,NeutralReturn)-.7f&&Angle<=std::max(0.f,NeutralReturn)+.7f)return {};
 // Engage near the learned click, with a small release margin to avoid gear flicker.
 const float FEnter=ForwardIdle-1.5f,REnter=ReverseIdle-1.5f;
 int Gear=0;
 if(Angle>=FEnter)Gear=1;
 else if(Angle<=-REnter)Gear=-1;
 else if(PreviousGear==1&&Angle>ForwardIdle-3.f)Gear=1;
 else if(PreviousGear==-1&&Angle<-(ReverseIdle-3.f))Gear=-1;
 if(!Gear)return {};
 const float Idle=Gear>0?ForwardIdleUpper:ReverseIdle,Full=Gear>0?ForwardFull:ReverseFull;
 // One degree of tolerance keeps a resting detent at idle despite small sensor noise.
 const float Power=std::clamp((std::abs(Angle)-Idle-1.f)/(Full-Idle-1.f),0.f,1.f);
 return {Gear,Power,Gear*(.13f+.87f*Power)};
}
}
