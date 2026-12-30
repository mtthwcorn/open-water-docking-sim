#include "../Source/UnrealDock/DockingPhysics.h"
#include <cassert>
#include <cstdio>
using namespace DockPhysics;
static Simulator Fresh(){Simulator Sim;Sim.DockEnabled=false;return Sim;}
static void Run(Simulator& Sim,Controls C,double Time,double Fps=60){for(int I=0;I<int(std::round(Time*Fps));I++)Sim.Advance(1/Fps,C);}
int main(){
 // Physical units and low-RPM response: doubling shaft RPM quadruples static
 // thrust below the envelope cap; forward inflow unloads the propeller.
 Parameters Prop;
 const double Idle=PropellerThrust(650,1,0,Prop);
 assert(Idle>370&&Idle<390);
 assert(std::abs(PropellerThrust(1300,1,0,Prop)/Idle-4)<1e-12);
 assert(PropellerThrust(700,1,0,Prop)>Idle*1.15);
 assert(PropellerThrust(650,1,1,Prop)<Idle);
 assert(PropellerThrust(650,-1,1,Prop)<-Idle*Prop.ReverseRatio);
 assert(PropellerThrust(650,0,0,Prop)==0);
 assert(PropellerThrust(0,1,0,Prop)==0);
 auto TwiceReduction=Prop;TwiceReduction.GearRatio*=2;
 assert(std::abs(PropellerThrust(650,1,0,TwiceReduction)/Idle-.25)<1e-12);
 const auto Original=Prop;assert(!FitTwinIdleSpeed(Prop,0)&&Prop.SurgeQuadratic==Original.SurgeQuadratic);
 assert(!FitTwinIdleSpeed(Prop,std::numeric_limits<double>::quiet_NaN()));
 Controls N,F,R,L,Right,Opposite;F.Gear[0]=F.Gear[1]=1;R.Gear[0]=R.Gear[1]=-1;
 L.Gear[0]=1;Right.Gear[1]=1;Opposite.Gear[0]=1;Opposite.Gear[1]=-1;
 auto A=Fresh();Run(A,N,30);assert(Length(A.S.Position)==0&&A.S.R==0);
 auto B=Fresh();Run(B,F,10);assert(B.S.Position.X>0&&std::abs(B.S.Position.Y)<1e-9&&std::abs(B.S.Yaw)<1e-9);
 auto C=Fresh();Run(C,R,10);assert(C.S.Position.X<0&&std::abs(C.S.Yaw)<1e-9);assert(std::abs(C.S.U)<B.S.U);
 auto D=Fresh();Run(D,L,5);
 const Vec Bow=PointVelocity(D.S,D.E,{4,0}),Stern=PointVelocity(D.S,D.E,{-4,0});
 assert(D.S.R>0&&D.S.Yaw>0&&Bow.Y>0&&Stern.Y<0);
 auto Mirror=Fresh();Run(Mirror,Right,5);assert(std::abs(D.S.Yaw+Mirror.S.Yaw)<1e-9&&std::abs(D.S.Position.Y+Mirror.S.Position.Y)<1e-9);
 auto Split=Fresh();Run(Split,Opposite,5);assert(Split.S.R>D.S.R);
 const double BeforeR=D.S.R,BeforeX=D.S.Position.X;Run(D,N,.5);
 assert(D.S.R>0&&D.S.R<BeforeR&&D.S.Position.X>BeforeX);assert(std::abs(D.S.Engines[0].Thrust)<.1);
 auto Bump=Fresh();Run(Bump,F,1);const double StartCoast=Bump.S.Position.X;
 // Let the short propeller rundown finish before comparing unpowered speed.
 Run(Bump,N,.5);const double StartSpeed=Bump.S.U;assert(Bump.S.Engines[0].Thrust==0);Run(Bump,N,2.5);
 assert(Bump.S.Position.X>StartCoast&&Bump.S.U>0&&Bump.S.U<StartSpeed);
 const double CoastDistance=Bump.S.Position.X;const double SpeedAfterCoast=Bump.S.U;Run(Bump,R,3);assert(Bump.S.U<SpeedAfterCoast);
 auto Steering=Fresh();F.Helm=20*Pi/180;Run(Steering,F,4);assert(Steering.S.R>0);
 auto BackSteering=Fresh();R.Helm=20*Pi/180;Run(BackSteering,R,4);assert(BackSteering.S.R<0);
 F.Helm=R.Helm=0;
 auto Shift=Fresh();Run(Shift,F,2);Shift.Advance(1./120,R);assert(Shift.S.Engines[0].Gear==0);Run(Shift,R,1);assert(Shift.S.Engines[0].Gear==-1&&Shift.S.Engines[0].Thrust<0);
 // Owner's approximate 3-kn reference calibrates equilibrium, not acceleration.
 auto Steady=Fresh();Run(Steady,F,240);
 assert(std::abs(Steady.S.U*1.9438444924406-3.0)<.015);
 assert(std::abs(Forces(Steady.S,Steady.P,Steady.E).U)<.001);
 // A small lever increase must produce a prompt, measurable increase in push.
 auto Slight=Fresh();auto SlightF=F;SlightF.Power[0]=SlightF.Power[1]=.05;
 Run(Slight,SlightF,10);assert(Slight.S.U>B.S.U*1.25);
 // Short engagement then neutral: no discarded impulse or sticky propulsion.
 double LastPulseSpeed=0,LastPulseDistance=0;
 for(double Duration:{.3,1.,2.}){
  auto Pulse=Fresh();Run(Pulse,F,Duration);const double Peak=Pulse.S.U;
  assert(Peak>LastPulseSpeed);LastPulseSpeed=Peak;
  Run(Pulse,N,3);assert(Pulse.S.U>0&&Pulse.S.Engines[0].Gear==0&&Pulse.S.Engines[0].Thrust==0);
  assert(Pulse.S.Position.X>LastPulseDistance);LastPulseDistance=Pulse.S.Position.X;
 }
 // Translation of boat and current together must not change propeller loading.
 auto FlowA=Fresh(),FlowB=Fresh();FlowA.S.U=FlowB.S.U=.8;
 FlowB.E.Current={1,0};FlowB.E.Wind={1,0};
 Run(FlowA,F,3);Run(FlowB,F,3);
 assert(std::abs(FlowA.S.Engines[0].Thrust-FlowB.S.Engines[0].Thrust)<1e-9);
 assert(std::abs(FlowA.S.U-FlowB.S.U)<1e-9);
 auto Slow=Fresh(),Fast=Fresh();Run(Slow,L,20,30);Run(Fast,L,20,144);
 assert(Length(Slow.S.Position-Fast.S.Position)<1e-7&&std::abs(Slow.S.Yaw-Fast.S.Yaw)<1e-7);
 auto Current=Fresh();Current.E.Current={.2,.3};Current.S.U=.2;Current.S.V=-.3;Run(Current,N,90);
 assert(Current.S.Position.Y>10&&std::abs(Current.S.V)<.01);
 auto Wind=Fresh();Wind.E.Wind={0,4.1155};Run(Wind,N,30);assert(Wind.S.Position.Y>1&&Wind.S.Yaw>0);
 // Unpowered motion must dissipate kinetic energy, not gain it through turning.
 for(double U:{-2.,0.,2.})for(double V:{-.5,0.,.5})for(double W:{-.2,0.,.2}){
  auto Test=Fresh();Test.S.U=U;Test.S.V=V;Test.S.R=W;
  double Last=Energy(Test.S,Test.P);
  for(int I=0;I<1200;I++){Test.Advance(1./120,N);const double Now=Energy(Test.S,Test.P);assert(Now<=Last+1e-7);Last=Now;}
 }
 // A side impact cannot pass through the pier or add impact energy.
 Simulator Hit;Hit.S.Position={0,6};Hit.S.V=1;const double ImpactEnergy=Energy(Hit.S,Hit.P);Run(Hit,N,3);
 assert(Hit.S.ImpactSpeed>0&&Hit.S.Position.Y<6.7&&Energy(Hit.S,Hit.P)<ImpactEnergy);
 auto Away=Fresh();Away.S.Position={100,8};assert(!ResolveDock(Away.S,Away.P,Away.E,Away.Pier));
 std::printf("PASS: rest, ahead/astern symmetry, LEFT ahead -> bow RIGHT/stern LEFT, mirrored turn, split gears, neutral coasting/yaw, gear bumps, reverse braking, steering, shift delay, 30/144 fps, current, wind, energy dissipation, dock collision\n");
 std::printf("Examples: both idle 10s = %.2f kn; left idle 5s yaw = %.2f deg, bow lateral = %.3f m/s, stern = %.3f m/s; 1s bump + 3s neutral = %.2f m\n",B.S.U*1.94384,Mirror.S.Yaw*-180/Pi,Bow.Y,Stern.Y,CoastDistance);
 std::printf("PASS: RPM-squared thrust, reduction, inflow/braking, short-pulse impulse, water-relative thrust, 3-kn owner reference (%.3f kn), and 5%% lever response (%.2f kn at 10s)\n",Steady.S.U*1.9438444924406,Slight.S.U*1.94384);
}
