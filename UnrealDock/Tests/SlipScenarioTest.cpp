#include "../Source/UnrealDock/DockingPhysics.h"
#include <cassert>
#include <cstdio>
using namespace DockPhysics;
static void Run(Simulator& S,double Seconds){Controls N;for(int I=0;I<int(Seconds*120);I++)S.Advance(1./120,N);}
int main(){
 Simulator S;S.SlipEnabled=true;S.Reset();
 assert(S.S.Position.X==S.Slip.Start.X&&S.S.Position.Y==0&&S.S.Yaw==0);
 Run(S,1);assert(!S.S.Contact&&S.S.ImpactSpeed==0);
 // The entire aligned approach is free of hidden obstacles until the back dock.
 for(double X=12.5;X>=-1.8;X-=.1){
  State A;A.Position={X,0};
  assert(!ResolveDock(A,S.P,S.E,S.Slip.Back));
  for(auto D:S.Slip.Fingers)assert(!ResolveDock(A,S.P,S.E,D));
  for(auto V:S.Slip.Neighbors)assert(!ResolveMooredBoat(A,S.P,S.E,V));
 }
 // Reverse contact includes the engines, which extend behind the transom.
 S.S.Position={-1.3,0};S.S.U=-.6;const double Before=Energy(S.S,S.P);Run(S,4);
 assert(S.S.ImpactSpeed>0&&S.S.Position.X>-2.09&&Energy(S.S,S.P)<Before);
 // Both finger piers stop side drift, preserving port/starboard symmetry.
 for(int Sign:{-1,1}){
  Simulator Side;Side.SlipEnabled=true;Side.S.Position={0,0};Side.S.V=Sign*.65;Run(Side,5);
  assert(Side.S.ImpactSpeed>0&&std::abs(Side.S.Position.Y)<.85);
 }
 // Moored boats use convex hulls rather than decorative, non-solid meshes.
 for(int Sign:{-1,1}){
  State A;A.Position={-1.4,Sign*2.0};A.V=Sign*.5;double E=Energy(A,S.P);
  assert(ResolveMooredBoat(A,S.P,S.E,{-1.4,Sign*4.6}));
  assert(A.ContactKind==2&&Energy(A,S.P)<E);
 }
 State Parked;Parked.Position=S.Slip.Target;
 assert(InSlip(Parked,S.P,S.E,S.Slip));
 auto NotParked=Parked;NotParked.Position=S.Slip.Start;assert(!InSlip(NotParked,S.P,S.E,S.Slip));
 NotParked=Parked;NotParked.Yaw=.3;assert(!InSlip(NotParked,S.P,S.E,S.Slip));
 NotParked=Parked;NotParked.U=.3;assert(!InSlip(NotParked,S.P,S.E,S.Slip));
 NotParked=Parked;NotParked.Engines[0].Gear=-1;assert(!InSlip(NotParked,S.P,S.E,S.Slip));
 NotParked=Parked;NotParked.Contact=true;assert(!InSlip(NotParked,S.P,S.E,S.Slip));
 std::puts("PASS: clear stern-first approach, outboard/back-dock contact, both finger piers, solid neighboring hulls, and docking completion constraints");
}
