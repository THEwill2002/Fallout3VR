#pragma once
#include "pose-link.h"
#include <cmath>
#include <algorithm>
// Provisional mouse-look bridge. Gain is not an engine calibration.
class AimInput {
 bool ready=false;float yaw=0,pitch=0;double carryX=0,carryY=0;
 ULONGLONG last=0;
public:
 void reset(){ready=false;carryX=carryY=0;last=0;}
 bool step(const SharedPose& pose,ULONGLONG now,LONG& dx,LONG& dy,float maxDelta=0.15f,bool continuous=false){
  dx=dy=0;
  const auto* q=pose.orientation;float norm=0;
  for(int i=0;i<4;i++){if(!std::isfinite(q[i])){reset();return false;}norm+=q[i]*q[i];}
  if(std::fabs(norm-1)>0.02f){reset();return false;}
  float nextYaw=std::atan2(-2*(q[0]*q[2]+q[1]*q[3]),1-2*(q[0]*q[0]+q[1]*q[1]));
  float nextPitch=-std::asin(std::clamp(2*(q[0]*q[3]-q[1]*q[2]),-1.0f,1.0f));
  if(continuous&&ready){
   const float pi=3.14159265359f,tau=2*pi;
   float otherYaw=nextYaw+pi,otherPitch=-pi-nextPitch;
   float normal=std::fabs(std::remainder(nextYaw-yaw,tau))+std::fabs(std::remainder(nextPitch-pitch,tau));
   float other=std::fabs(std::remainder(otherYaw-yaw,tau))+std::fabs(std::remainder(otherPitch-pitch,tau));
   if(other<normal){nextYaw=otherYaw;nextPitch=otherPitch;}
   nextPitch=pitch+std::remainder(nextPitch-pitch,tau);
   // Heading is undefined when the forward direction is vertical.
   if(std::fabs(std::cos(nextPitch))<0.05f)nextYaw=yaw;
  }
  if(!ready||now<last||now-last>200){yaw=nextYaw;pitch=nextPitch;last=now;ready=true;return false;}
  if(now-last<10)return false;
  float x=std::remainder(nextYaw-yaw,6.283185307f),y=nextPitch-pitch;
  yaw=nextYaw;pitch=nextPitch;last=now;
  // Drop discontinuities (tracking reset), rather than queue a sudden turn.
  if(std::fabs(x)>maxDelta||std::fabs(y)>maxDelta){carryX=carryY=0;return false;}
  carryX+=x*500;carryY+=y*500;
  dx=static_cast<LONG>(carryX);dy=static_cast<LONG>(carryY);
  carryX-=dx;carryY-=dy;return dx!=0||dy!=0;
 }
};

