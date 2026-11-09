#pragma once
#include <cmath>
#include <windows.h>
// Caller gates equipped weapon/context. Require sustained motion, not a single sample.
struct SwingDetector {
 float previous[3]{},start[3]{},travel=0;ULONGLONG time=0,quiet=0,lastSwing=0;bool armed=false;unsigned fastSamples=0;
 void reset(){time=quiet=0;armed=false;travel=0;fastSamples=0;}
 bool update(bool enabled,const float* position,ULONGLONG now){
  if(!enabled){reset();return false;}
  for(int i=0;i<3;i++)if(!std::isfinite(position[i])){reset();return false;}
  if(!time||now<=time||now-time>100){reset();for(int i=0;i<3;i++)previous[i]=position[i];time=now;return false;}
  if(!fastSamples)for(int i=0;i<3;i++)start[i]=previous[i];
  float distance=0;for(int i=0;i<3;i++){float d=position[i]-previous[i];distance+=d*d;previous[i]=position[i];}
  float dt=static_cast<float>(now-time),speedSquared=distance*1000000.f/(dt*dt);time=now;
  if(speedSquared>64){armed=false;quiet=0;travel=0;fastSamples=0;return false;}
  if(speedSquared<.1225f){if(!quiet)quiet=now;if(now-quiet>=250)armed=true;}else quiet=0;
  if(armed&&speedSquared>2.25f){travel+=std::sqrt(distance);++fastSamples;}else {travel=0;fastSamples=0;}
  float net=0;for(int i=0;i<3;i++){float d=position[i]-start[i];net+=d*d;}
  if(armed&&fastSamples>=2&&travel>=.08f&&net>=.08f*.08f&&(!lastSwing||(now>=lastSwing&&now-lastSwing>500))){armed=false;lastSwing=now;travel=0;fastSamples=0;return true;}
  return false;
 }
};

// A short virtual probe detects wrist rotation as well as hand translation.
// It is a gesture detector only: the game still performs the native melee hit.
inline bool MeleeProbe(const float* hand,const float* head,const float* q,float* out){
 float n=0;for(int i=0;i<4;i++){if(!std::isfinite(q[i]))return false;n+=q[i]*q[i];}
 if(n<.5f||n>1.5f)return false;
 float x=q[0],y=q[1],z=q[2],w=q[3];
 float forward[3]={-2*(x*z+w*y)/n,-2*(y*z-w*x)/n,-1+2*(x*x+y*y)/n};
 for(int i=0;i<3;i++){if(!std::isfinite(hand[i])||!std::isfinite(head[i]))return false;out[i]=hand[i]-head[i]+.35f*forward[i];}
 return true;
}
struct WeaponSwing {
 SwingDetector detector;unsigned weapon=0;ULONGLONG packet=0;float worldPrevious[3]{},worldStart[3]{};bool worldReady=false;
 bool update(bool enabled,unsigned id,const float* position,ULONGLONG timestamp,const float* world=nullptr){
  if(!enabled||!id){detector.reset();weapon=0;packet=0;worldReady=false;return false;}
  if(id!=weapon||timestamp<packet){if(timestamp<packet)detector=SwingDetector{};else detector.reset();packet=0;weapon=id;worldReady=false;}
  if(world)for(int i=0;i<3;i++)if(!std::isfinite(world[i])){detector.reset();worldReady=false;packet=0;return false;}
  if(timestamp==packet)return false;
  if(world){
   if(!worldReady||!detector.fastSamples)for(int i=0;i<3;i++)worldStart[i]=worldReady?worldPrevious[i]:world[i];
   for(int i=0;i<3;i++)worldPrevious[i]=world[i];worldReady=true;
  }
  packet=timestamp;bool swing=detector.update(true,position,timestamp);
  if(swing&&world){float distance=0;for(int i=0;i<3;i++){float d=world[i]-worldStart[i];distance+=d*d;}return distance>=.08f*.08f;}
  return swing;
 }
};

// Owns the short native attack request. Context/weapon changes cancel a pending
// pulse immediately; a new weapon must rest before it can request another attack.
struct MeleeAttack {
 WeaponSwing swing;unsigned weapon=0;ULONGLONG until=0,lastTime=0;bool requested=false;
 bool update(bool enabled,unsigned id,const float* relative,const float* world,ULONGLONG packet,ULONGLONG now){
  requested=false;
  if(!enabled||id!=weapon||now<lastTime)until=0;
  lastTime=now;weapon=enabled?id:0;
  if(swing.update(enabled,id,relative,packet,world)){until=now+60;requested=true;}
  return enabled&&id&&until>now;
 }
};
