#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

// SI units throughout. Body +x = bow, +y = starboard; +yaw = bow to starboard.
// Low-speed surge/sway/yaw model, diagonal added mass and energy-neutral Coriolis
// terms, following https://www.fossen.biz/html/marineCraftModel.html .
// Hull dimensions are Sailfish 282; hydrodynamic/propeller coefficients are estimates.
namespace DockPhysics {
constexpr double Pi=3.141592653589793;
struct Vec {
 double X=0,Y=0;
 Vec operator+(Vec B)const{return {X+B.X,Y+B.Y};}
 Vec operator-(Vec B)const{return {X-B.X,Y-B.Y};}
 Vec operator*(double K)const{return {X*K,Y*K};}
};
inline double Dot(Vec A,Vec B){return A.X*B.X+A.Y*B.Y;}
inline double Cross(Vec A,Vec B){return A.X*B.Y-A.Y*B.X;}
inline Vec Rotate(Vec A,double Yaw){return {std::cos(Yaw)*A.X-std::sin(Yaw)*A.Y,std::sin(Yaw)*A.X+std::cos(Yaw)*A.Y};}
inline double Length(Vec A){return std::hypot(A.X,A.Y);}
struct Parameters {
 double Length=8.5344,Beam=2.8956,Mass=4300,AddedSurge=300,AddedSway=3500,AddedYaw=9000;
 double EngineX=-4.25,EngineSpacing=.8; // Estimated 31.5-inch engine centers; tune to measured installation.
 double MaxThrust=8500,ReverseRatio=.62,MaxRPM=6000,IdleRPM=650;
 // DF300AP reduction is published; propeller and open-water curve are estimates.
 // Kt(J) is a bounded low-speed approximation, not a measured Suzuki propeller map.
 double GearRatio=2.08,PropellerDiameter=.4064,WaterDensity=1025;
 double StaticKt=.50,ZeroThrustAdvance=1.25,WakeFraction=.10;
 double ReferenceIdleKnots=3.0; // Owner's approximate twin-engine, calm-water idle speed.
 double SurgeLinear=35,SurgeQuadratic=125,CrossflowLinear=130,CrossflowQuadratic=310,YawLinear=900;
 double WindAreaFront=5.5,WindAreaSide=13.0,WindCenter=.65;
 double Mx()const{return Mass+AddedSurge;}
 double My()const{return Mass+AddedSway;}
 double Iz()const{return Mass*(Length*Length+Beam*Beam)/12+AddedYaw;}
};
struct Controls {int Gear[2]={0,0};double Power[2]={0,0};double Helm=0;};
struct Environment {Vec Current,Wind;}; // World-frame velocity TOWARD these directions, m/s.
struct Engine {int Request=0,Gear=0,LastDirection=0;double ShiftRemaining=0,Power=0,Thrust=0,RPM=650;};
struct State {Vec Position;double Yaw=0,U=0,V=0,R=0;Engine Engines[2];double Helm=0,ImpactSpeed=0;bool Contact=false;int ContactKind=0;};
struct Dock {double MinX=-12,MaxX=24,MinY=8,MaxY=11;};
struct SlipLayout {
 Dock Back{-9,-7,-8,8};
 std::array<Dock,2> Fingers={{{-7,5.5,-2.9,-2.2},{-7,5.5,2.2,2.9}}};
 std::array<Vec,2> Neighbors={{{-1.4,-4.6},{-1.4,4.6}}};
 Vec Start{12.5,0},Target{-1.2,0};
 double HalfWidth=2.2,MouthX=5.5;
};
// n is propeller rev/s, not engine RPM. J uses water-relative inflow at each motor.
// T = rho n^2 D^4 Kt(J); rated thrust cap bounds the unvalidated high-RPM envelope.
inline double PropellerThrust(double RPM,int Gear,double AxialWaterSpeed,const Parameters& P){
 if(!Gear||!std::isfinite(RPM)||!std::isfinite(AxialWaterSpeed)||RPM<=0)return 0;
 const double Direction=Gear>0?1.:-1.,N=RPM/(60*P.GearRatio),D=P.PropellerDiameter;
 const double J=Direction*AxialWaterSpeed*(1-P.WakeFraction)/(N*D);
 // Negative J is braking against existing motion; high positive J can windmill.
 const double Kt=P.StaticKt*std::clamp(1-J/P.ZeroThrustAdvance,-.35,1.8);
 const double T=P.WaterDensity*N*N*D*D*D*D*Kt;
 return Direction*std::clamp(T,-P.MaxThrust,P.MaxThrust)*(Gear<0?P.ReverseRatio:1.);
}
// One speed identifies only drag/thrust balance, not absolute thrust or inertia.
// Preserve the explicit static propeller estimate; fit quadratic surge drag only.
inline bool FitTwinIdleSpeed(Parameters& P,double Knots){
 if(!std::isfinite(Knots)||Knots<1||Knots>5)return false;
 const double U=Knots/1.9438444924406;
 const double AirDrag=.5*1.225*.85*P.WindAreaFront*U*U;
 const double Quadratic=(2*PropellerThrust(P.IdleRPM,1,U,P)-P.SurgeLinear*U-AirDrag)/(U*U);
 if(!std::isfinite(Quadratic)||Quadratic<=0)return false;
 P.SurgeQuadratic=Quadratic;P.ReferenceIdleKnots=Knots;return true;
}
inline Vec GroundVelocity(const State& S,const Environment& E){return Rotate({S.U,S.V},S.Yaw)+E.Current;}
inline Vec PointVelocity(const State& S,const Environment& E,Vec BodyPoint){return GroundVelocity(S,E)+Rotate({-S.R*BodyPoint.Y,S.R*BodyPoint.X},S.Yaw);}
inline double Energy(const State& S,const Parameters& P){return .5*(P.Mx()*S.U*S.U+P.My()*S.V*S.V+P.Iz()*S.R*S.R);}
inline std::array<Vec,9> Hull(const Parameters& P){
 const double L=P.Length,B=P.Beam;
 return {{{-.48*L,-.46*B},{-.10*L,-.5*B},{.23*L,-.42*B},{.43*L,-.23*B},{.52*L,0},
          {.43*L,.23*B},{.23*L,.42*B},{-.10*L,.5*B},{-.48*L,.46*B}}};
}
// Extend the stern footprint to include the outboards when backing toward a dock.
inline std::array<Vec,11> CollisionHull(const Parameters& P){
 const auto H=Hull(P);std::array<Vec,11> Result;
 Result[0]={std::min(P.EngineX-.69,H[0].X),-P.EngineSpacing*.5-.325};
 for(int I=0;I<9;I++)Result[I+1]=H[I];
 Result[10]={Result[0].X,-Result[0].Y};return Result;
}
inline bool InSlip(const State& S,const Parameters& P,const Environment& E,const SlipLayout& Slip){
 if(S.Contact||std::abs(std::remainder(S.Yaw,2*Pi))>6*Pi/180||
    std::abs(S.Position.X-Slip.Target.X)>.65||std::abs(S.Position.Y)>.4||
    Length(GroundVelocity(S,E))>.12||std::abs(S.R)>.8*Pi/180||
    S.Engines[0].Gear||S.Engines[1].Gear)return false;
 for(Vec V:CollisionHull(P)){
  V=S.Position+Rotate(V,S.Yaw);
  if(V.X<Slip.Back.MaxX+.12||V.X>Slip.MouthX||std::abs(V.Y)>Slip.HalfWidth-.1)return false;
 }
 return true;
}
inline void UpdateEngine(Engine& E,int Gear,double Power,double Dt,const Parameters& P,double AxialWaterSpeed=0){
 Gear=Gear>0?1:Gear<0?-1:0;Power=std::isfinite(Power)?std::clamp(Power,0.,1.):0;
 if(Gear!=E.Request){
  E.Request=Gear;E.Gear=0;
  E.ShiftRemaining=Gear?(E.LastDirection&&Gear!=E.LastDirection?.32:.12):0;
 }
 if(Gear&&E.ShiftRemaining>0){E.ShiftRemaining=std::max(0.,E.ShiftRemaining-Dt);if(E.ShiftRemaining==0){E.Gear=Gear;E.LastDirection=Gear;}}
 const double DesiredPower=E.Gear?Power:0;
 E.Power+=(DesiredPower-E.Power)*(1-std::exp(-Dt/.35));
 E.RPM=P.IdleRPM+(P.MaxRPM-P.IdleRPM)*E.Power;
 // Use actual RPM squared, including idle RPM. Squaring only added lever power
 // creates an artificial flat response just beyond the gear click.
 const double Target=PropellerThrust(E.RPM,E.Gear,AxialWaterSpeed,P);
 const double Tau=E.Gear?.18:.045; // Neutral disengages propulsion quickly, not vessel momentum.
 E.Thrust+=(Target-E.Thrust)*(1-std::exp(-Dt/Tau));
 if(!E.Gear&&std::abs(E.Thrust)<.1)E.Thrust=0;
}
struct Acceleration {double U,V,R;};
inline Acceleration Forces(const State& S,const Parameters& P,const Environment& E){
 double X=-P.SurgeLinear*S.U-P.SurgeQuadratic*S.U*std::abs(S.U),Y=0,N=-P.YawLinear*S.R;
 for(int I=0;I<2;I++){
  const Vec Arm{P.EngineX,(I==0?-.5:.5)*P.EngineSpacing};
  const Vec F{S.Engines[I].Thrust*std::cos(S.Helm),-S.Engines[I].Thrust*std::sin(S.Helm)};
  X+=F.X;Y+=F.Y;N+=Cross(Arm,F);
  // Passive lower-unit resistance provides limited steerage while coasting.
  const Vec LocalFlow{S.U-S.R*Arm.Y,S.V+S.R*Arm.X};
  const Vec Normal{std::sin(S.Helm),std::cos(S.Helm)};
  const double Across=Dot(LocalFlow,Normal);
  const Vec Drag=Normal*(-45*Across*std::hypot(LocalFlow.X,LocalFlow.Y));
  X+=Drag.X;Y+=Drag.Y;N+=Cross(Arm,Drag);
 }
 // Integrate lateral resistance along the hull; local flow includes yaw at each strip.
 constexpr int Strips=16;const double Dx=P.Length/Strips;
 for(int I=0;I<Strips;I++){
  const double Xp=-P.Length*.5+(I+.5)*Dx,Flow=S.V+S.R*Xp;
  const double Fy=-(P.CrossflowLinear*Flow+P.CrossflowQuadratic*Flow*std::abs(Flow))*Dx;
  Y+=Fy;N+=Xp*Fy;
 }
 const Vec Wind=Rotate(E.Wind-GroundVelocity(S,E),-S.Yaw);
 const double Wx=.5*1.225*.85*P.WindAreaFront*Wind.X*std::abs(Wind.X);
 const double Wy=.5*1.225*1.05*P.WindAreaSide*Wind.Y*std::abs(Wind.Y);
 X+=Wx;Y+=Wy;N+=P.WindCenter*Wy;
 return {(X+P.My()*S.V*S.R)/P.Mx(),(Y-P.Mx()*S.U*S.R)/P.My(),(N+(P.Mx()-P.My())*S.U*S.V)/P.Iz()};
}
template<size_t N> inline bool ResolveObstacle(State& S,const Parameters& P,const Environment& E,const std::array<Vec,N>& Corners,int Kind){
 const auto Local=CollisionHull(P);constexpr int HullCount=11;std::array<Vec,HullCount> World;
 for(int I=0;I<HullCount;I++)World[I]=S.Position+Rotate(Local[I],S.Yaw);
 double Depth=std::numeric_limits<double>::max();Vec Normal;
 for(int I=0;I<HullCount+(int)N;I++){
  const int K=I-HullCount;
  const Vec Edge=I<HullCount?World[(I+1)%HullCount]-World[I]:Corners[(K+1)%N]-Corners[K];
  const double Len=Length(Edge);if(Len<1e-9)continue;
  const Vec Axis{-Edge.Y/Len,Edge.X/Len};
  double AMin=1e30,AMax=-1e30,BMin=1e30,BMax=-1e30;
  for(Vec V:World){const double Q=Dot(V,Axis);AMin=std::min(AMin,Q);AMax=std::max(AMax,Q);}
  for(Vec V:Corners){const double Q=Dot(V,Axis);BMin=std::min(BMin,Q);BMax=std::max(BMax,Q);}
  if(AMax<=BMin||BMax<=AMin)return false;
  const double Positive=BMax-AMin,Negative=AMax-BMin,Overlap=std::min(Positive,Negative);
  if(Overlap<Depth){Depth=Overlap;Normal=Axis*(Positive<Negative?1.:-1.);}
 }
 double Support=1e30;for(Vec V:World)Support=std::min(Support,Dot(V,Normal));
 Vec Point;int Count=0;for(Vec V:World)if(Dot(V,Normal)<Support+.08){Point=Point+V;Count++;}Point=Point*(1./Count);
 const Vec Arm=Point-S.Position,NBody=Rotate(Normal,-S.Yaw);
 Vec ContactVelocity=GroundVelocity(S,E)+Vec{-S.R*Arm.Y,S.R*Arm.X};
 const double Closing=Dot(ContactVelocity,Normal);
 if(Closing<0){
  S.ImpactSpeed=std::max(S.ImpactSpeed,-Closing);
  const double Lever=Cross(Arm,Normal),InvMass=NBody.X*NBody.X/P.Mx()+NBody.Y*NBody.Y/P.My()+Lever*Lever/P.Iz();
  const double J=-1.03*Closing/InvMass;
  S.U+=J*NBody.X/P.Mx();S.V+=J*NBody.Y/P.My();S.R+=J*Lever/P.Iz();
  const Vec Tangent{-Normal.Y,Normal.X},TB=Rotate(Tangent,-S.Yaw);
  const double TL=Cross(Arm,Tangent),TInv=TB.X*TB.X/P.Mx()+TB.Y*TB.Y/P.My()+TL*TL/P.Iz();
  ContactVelocity=GroundVelocity(S,E)+Vec{-S.R*Arm.Y,S.R*Arm.X};
  const double JT=std::clamp(-Dot(ContactVelocity,Tangent)/TInv,-.25*J,.25*J);
  S.U+=JT*TB.X/P.Mx();S.V+=JT*TB.Y/P.My();S.R+=JT*TL/P.Iz();
 }
 S.Position=S.Position+Normal*(std::max(0.,Depth-.002)*.85);S.Contact=true;S.ContactKind=Kind;return true;
}
inline bool ResolveDock(State& S,const Parameters& P,const Environment& E,const Dock& D){
 return ResolveObstacle(S,P,E,std::array<Vec,4>{{{D.MinX,D.MinY},{D.MaxX,D.MinY},{D.MaxX,D.MaxY},{D.MinX,D.MaxY}}},1);
}
inline bool ResolveMooredBoat(State& S,const Parameters& P,const Environment& E,Vec Position){
 auto Outline=CollisionHull(P);for(auto& V:Outline)V=V+Position;
 return ResolveObstacle(S,P,E,Outline,2);
}
inline void Step(State& S,const Controls& C,const Environment& E,const Parameters& P,double Dt,const Dock* D=nullptr){
 const double Target=std::clamp(C.Helm,-30*Pi/180,30*Pi/180);
 S.Helm+=std::clamp(Target-S.Helm,-35*Pi/180*Dt,35*Pi/180*Dt);
 for(int I=0;I<2;I++){
  const double Y=(I==0?-.5:.5)*P.EngineSpacing;
  const Vec LocalFlow{S.U-S.R*Y,S.V+S.R*P.EngineX};
  const double Axial=Dot(LocalFlow,{std::cos(S.Helm),-std::sin(S.Helm)});
  UpdateEngine(S.Engines[I],C.Gear[I],C.Power[I],Dt,P,Axial);
 }
 // Midpoint integration keeps the coupled velocities stable at the fixed 120 Hz step.
 const Acceleration A=Forces(S,P,E);State Mid=S;
 Mid.U+=A.U*Dt*.5;Mid.V+=A.V*Dt*.5;Mid.R+=A.R*Dt*.5;Mid.Yaw+=S.R*Dt*.5;
 const Acceleration B=Forces(Mid,P,E);
 S.Position=S.Position+GroundVelocity(Mid,E)*Dt;S.Yaw=std::remainder(S.Yaw+Mid.R*Dt,2*Pi);
 S.U+=B.U*Dt;S.V+=B.V*Dt;S.R+=B.R*Dt;
 S.Contact=false;S.ContactKind=0;if(D)ResolveDock(S,P,E,*D);
}
struct Simulator {
 Parameters P;Environment E;State S;Dock Pier;SlipLayout Slip;double Remainder=0;bool DockEnabled=true,SlipEnabled=false;
 Simulator(){FitTwinIdleSpeed(P,P.ReferenceIdleKnots);}
 void Advance(double Seconds,const Controls& C){
  if(!std::isfinite(Seconds)||Seconds<=0)return;
  Remainder+=std::min(Seconds,.25); // Do not advance through a long OS stall.
  constexpr double Fixed=1./120;
  while(Remainder+1e-10>=Fixed){
   Step(S,C,E,P,Fixed,DockEnabled&&!SlipEnabled?&Pier:nullptr);
   if(DockEnabled&&SlipEnabled)for(int Pass=0;Pass<2;Pass++){
    ResolveDock(S,P,E,Slip.Back);for(const auto& Finger:Slip.Fingers)ResolveDock(S,P,E,Finger);
    for(Vec V:Slip.Neighbors)ResolveMooredBoat(S,P,E,V);
   }
   Remainder-=Fixed;
  }
 }
 void Reset(){S={};S.Position=SlipEnabled?Slip.Start:Vec{-10,-3};S.Yaw=SlipEnabled?0:10*Pi/180;const Vec Water=Rotate(E.Current,-S.Yaw);S.U=-Water.X;S.V=-Water.Y;Remainder=0;}
 void Disengage(){for(auto& Engine:S.Engines)Engine={};Remainder=0;}
};
}
