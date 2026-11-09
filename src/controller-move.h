#pragma once
#include <cmath>
#include "head-math.h"
class SmoothTurn {
 bool armed=false;unsigned long long last=0;
public:
 float update(bool enabled,float x,float y,unsigned long long now){
  if(!enabled||!std::isfinite(x)||!std::isfinite(y)||std::fabs(x)>1||std::fabs(y)>1){armed=false;last=0;return 0;}
  if(std::hypot(x,y)<0.25f)armed=true;
  auto elapsed=last&&now>=last?now-last:0;last=now;
  if(elapsed>100){armed=false;return 0;}
  if(!armed||std::fabs(x)<0.25f||std::fabs(y)>0.65f)return 0;
  float magnitude=(std::fabs(x)-0.25f)/0.75f;
  return (x>0?1:-1)*magnitude*1.5707963268f*static_cast<float>(elapsed)/1000; // 90 degrees/second.
 }
};
class SnapTurn {
 bool armed=false;
public:
 int update(bool enabled,float x,float y){
  if(!enabled||!std::isfinite(x)||!std::isfinite(y)||std::fabs(x)>1||std::fabs(y)>1){armed=false;return 0;}
  if(std::hypot(x,y)<0.25f)armed=true;
  if(armed&&std::fabs(x)>0.7f&&std::fabs(y)<0.45f){armed=false;return x>0?1:-1;}
  return 0;
 }
};
// D3D row-vector view: rotate its world XY basis, retaining translation/pitch.
inline void TurnViewBasis(float* view,float radians){
 float c=std::cos(radians),s=std::sin(radians);
 for(int i=0;i<3;i++){float x=view[i],y=view[4+i];view[i]=c*x+s*y;view[4+i]=-s*x+c*y;}
}
// Eight-direction keyboard bridge; horizontal reference-head basis.
inline bool HeadRelativeStick(const CameraMotion& motion,float x,float y,float out[2]){
 if(!std::isfinite(x)||!std::isfinite(y)||std::fabs(x)>1||std::fabs(y)>1)return false;
 const float* q=motion.rotation;
 float fx=2*(q[0]*q[2]+q[1]*q[3]),fz=1-2*(q[0]*q[0]+q[1]*q[1]);
 float n=std::hypot(fx,fz);if(!std::isfinite(n)||n<0.05f)return false;fx/=n;fz/=n;
 float rx=motion.independentAim?motion.cameraRebase[0]:1,rz=motion.independentAim?motion.cameraRebase[6]:0;
 n=std::hypot(rx,rz);if(!std::isfinite(n)||n<0.05f)return false;rx/=n;rz/=n;
 float dx=fz*x+fx*y,dz=-fx*x+fz*y;
 out[0]=dx*rx+dz*rz;out[1]=-dx*rz+dz*rx;return true;
}
// Flatten the visual head direction in GAME world XY, then express it in
// the actor's yaw frame. Pitch/roll of the native swim camera are irrelevant.
class LocomotionHeading {
 float heading[2]{};bool ready=false;
public:
 void reset(){ready=false;}
 bool transform(const float* q,const float* reference,float yaw,float x,float y,float out[2]){
  if(!std::isfinite(yaw)||!std::isfinite(x)||!std::isfinite(y)||std::fabs(x)>1||std::fabs(y)>1)return false;
  float length=0;for(int i=0;i<4;i++){if(!std::isfinite(q[i]))return false;length+=q[i]*q[i];}
  if(length<.98f||length>1.02f)return false;
  float forward[3]={2*(q[0]*q[2]+q[1]*q[3]),2*(q[1]*q[2]-q[0]*q[3]),1-2*(q[0]*q[0]+q[1]*q[1])};
  float world[2]{};
  for(int r=0;r<2;r++)for(int k=0;k<3;k++){if(!std::isfinite(reference[r*4+k]))return false;world[r]+=reference[r*4+k]*forward[k];}
  float n=std::hypot(world[0],world[1]);
  if(n>.05f){heading[0]=world[0]/n;heading[1]=world[1]/n;ready=true;}
  if(!ready){heading[0]=std::sin(yaw);heading[1]=std::cos(yaw);ready=true;}
  // Keep the last horizontal direction at the vertical poles.
  float dx=heading[1]*x+heading[0]*y,dy=-heading[0]*x+heading[1]*y;
  out[0]=dx*std::cos(yaw)-dy*std::sin(yaw);out[1]=dx*std::sin(yaw)+dy*std::cos(yaw);
  return true;
 }
};
class ControllerMove {
 bool held[4]{},armed=false,gap=false,resume=false;unsigned long long gapStart=0;
 template<class Send> void apply(bool enabled,float x,float y,Send send){
  bool want[4]{};
  if(!enabled||!std::isfinite(x)||!std::isfinite(y)||std::fabs(x)>1.42f||std::fabs(y)>1.42f)armed=false;
  else {
   if(std::hypot(x,y)<0.25f)armed=true;
   if(armed){float directions[4]={y,-y,-x,x};for(int i=0;i<4;i++)want[i]=directions[i]>(held[i]?0.30f:0.45f);}
  }
  // Release previous directions before pressing their opposites.
  for(int i=0;i<4;i++)if(held[i]&&!want[i]&&send(i,false))held[i]=false;
  for(int i=0;i<4;i++)if(!held[i]&&want[i]&&!held[i^1]&&send(i,true))held[i]=true;
 }
public:
 template<class Send> void update(bool enabled,float x,float y,Send send){gap=resume=false;apply(enabled,x,y,send);}
 template<class Send> void updateInput(bool context,bool available,float x,float y,unsigned long long now,Send send){
  if(!context){update(false,0,0,send);return;}
  available=available&&std::isfinite(x)&&std::isfinite(y)&&std::fabs(x)<=1.42f&&std::fabs(y)<=1.42f;
  if(!available){
   if(!gap){resume=armed;gapStart=now;gap=true;}
   if(now<gapStart||now-gapStart>250)resume=false;
   apply(false,0,0,send);return; // Release immediately during a tracking gap.
  }
  if(gap){armed=resume&&now>=gapStart&&now-gapStart<=250;gap=resume=false;}
  apply(true,x,y,send);
 }
};
