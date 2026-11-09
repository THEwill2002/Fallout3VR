#pragma once
#include "head-math.h"
// Keep engine-side visibility/animation/audio looking in the same direction as
// the shader camera. Feedback uses the observed native view, not accumulated
// mouse counts. The renderer still cancels that view and applies the exact pose.
inline bool NativeHeadAngles(const float* reference,const float* q,const float* nativeView,float target[2],float observed[2]){
 float norm=0;for(int i=0;i<4;i++){if(!std::isfinite(q[i]))return false;norm+=q[i]*q[i];}
 if(std::fabs(norm-1)>.02f)return false;
 for(int i=0;i<16;i++)if(!std::isfinite(reference[i])||!std::isfinite(nativeView[i]))return false;
 float f[3]={2*(q[0]*q[2]+q[1]*q[3]),2*(q[1]*q[2]-q[0]*q[3]),1-2*(q[0]*q[0]+q[1]*q[1])},world[3]{};
 for(int r=0;r<3;r++)for(int k=0;k<3;k++)world[r]+=reference[r*4+k]*f[k];
 float horizontal=std::hypot(world[0],world[1]),nativeHorizontal=std::hypot(nativeView[2],nativeView[6]);
 if(nativeHorizontal<.01f)return false;
 observed[0]=std::atan2(nativeView[2],nativeView[6]);observed[1]=std::atan2(-nativeView[10],nativeHorizontal);
 target[0]=horizontal>.05f?std::atan2(world[0],world[1]):observed[0];
 // Engine pitch has a limited range. The VR shader retains unrestricted pitch.
 target[1]=std::clamp(std::atan2(-world[2],horizontal),-1.35f,1.35f);
 return true;
}
class NativeHeadFollow {
 struct Axis {float radiansPerCount=.002f,previous=0;long sent=0;unsigned noMotion=0;};
 Axis axes[2];unsigned long long last=0;unsigned generation=0;
public:
 float error[2]{};
 void reset(){for(auto& a:axes){a.sent=0;a.noMotion=0;}last=0;error[0]=error[1]=0;}
 bool step(bool enabled,unsigned gen,unsigned long long now,const float target[2],const float observed[2],long& dx,long& dy){
  dx=dy=0;
  if(!enabled){reset();return false;}
  for(int i=0;i<2;i++)if(!std::isfinite(target[i])||!std::isfinite(observed[i])){reset();return false;}
  if(generation!=gen){reset();generation=gen;}
  if(!last||now<=last||now-last>100){for(int i=0;i<2;i++){axes[i].previous=observed[i];axes[i].sent=0;}last=now;return false;}
  float dt=static_cast<float>(now-last)*.001f;last=now;long counts[2]{};
  for(int i=0;i<2;i++){
   auto& a=axes[i];float change=std::remainder(observed[i]-a.previous,6.283185307f);
   error[i]=std::remainder(target[i]-observed[i],6.283185307f);
   // Keep at most one outstanding command on each axis. Windows/game input
   // can arrive several frames late; comparing that response against a newer
   // command would learn the wrong gain/sign and create feedback oscillation.
   if(a.sent){
    if(std::fabs(change)<.00005f){if(++a.noMotion>=8){a.sent=0;a.noMotion=0;}continue;}
    if(std::abs(a.sent)>=2&&std::fabs(change)<.3f){
     float measured=change/a.sent;
     if(std::fabs(measured)>=.0001f&&std::fabs(measured)<=.02f)a.radiansPerCount=a.radiansPerCount*measured<0?measured:.5f*(a.radiansPerCount+measured);
    }
    a.sent=0;a.noMotion=0;
   }
   a.previous=observed[i];
   if(std::fabs(error[i])<.002f){a.sent=0;continue;}
   float correction=std::clamp(error[i]*.55f,-std::min(.12f,dt*4.f),std::min(.12f,dt*4.f));
   counts[i]=std::clamp(static_cast<long>(std::lround(correction/a.radiansPerCount)),-120L,120L);a.sent=counts[i];
  }
  dx=counts[0];dy=counts[1];return dx||dy;
 }
};
