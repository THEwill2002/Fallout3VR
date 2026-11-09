#define NOMINMAX
#include <windows.h>
#include "head-math.h"
#include <cstdio>
#include <chrono>
__declspec(noinline) bool transform(const float* p,const float* m,const CameraMotion& c,float* out){return TransformCamera(p,m,c,out);}
int main(){
 float projection[16]={1.3f,0,0,0,0,1.7f,0,0,0,0,1.0001f,1,0,0,-5,0};
 float matrix[16]={1.3f,0,0,0,0,1.7f,0,0,0,0,1.0001f,0,0,0,1,100},out[16];
 CameraMotion motion;motion.eyeProjection=true;motion.independentAim=true;
 motion.fov[0]=-.82f;motion.fov[1]=.79f;motion.fov[2]=.8f;motion.fov[3]=-.81f;
 double sum=0;auto start=std::chrono::steady_clock::now();
 for(unsigned frame=0;frame<1000;frame++){
  float angle=static_cast<float>(frame%600)*.01f;
  motion.rotation[1]=std::sin(angle*.5f);motion.rotation[3]=std::cos(angle*.5f);
  motion.translation[0]=std::sin(angle)*12;motion.translation[1]=std::cos(angle)*8;
  motion.fov[0]=frame%2?-.79f:-.82f;
  for(unsigned draw=0;draw<2000;draw++){
   // Different objects, one common camera per frame; occasional hand basis.
   matrix[3]=static_cast<float>(draw%71)*11;matrix[7]=static_cast<float>(draw%17)*4;
   matrix[15]=10+static_cast<float>(draw);matrix[11]=projection[10]*matrix[15]+projection[14];
   motion.cameraRebase[0]=motion.cameraRebase[8]=draw%1000==999?0.f:1.f;
   motion.cameraRebase[2]=draw%1000==999?1.f:0.f;motion.cameraRebase[6]=-motion.cameraRebase[2];
   if(!transform(projection,matrix,motion,out))return 1;sum+=out[3]+out[7]+out[11]+out[15];
  }
 }
 double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 printf("camera draws=2000000 frames=1000 ms=%.3f checksum=%.9f CPU-only, not game FPS\n",ms,sum);
}
