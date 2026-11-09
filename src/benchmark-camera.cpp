#define NOMINMAX
#include <windows.h>
#include "head-math.h"
#include <cstdio>
#include <chrono>
__declspec(noinline) bool run(const float* p,const float* m,const CameraMotion& motion,float* out){return TransformCamera(p,m,motion,out);}
int main(){
 float p[16]={1.3f,0,0,0,0,1.7f,0,0,0,0,1.0001f,1,0,0,-5,0};
 float m[16]={1.3f,0,0,0,0,1.7f,0,0,0,0,1.0001f,95.01f,0,0,1,100},out[16];
 CameraMotion motion;motion.eyeProjection=true;motion.fov[0]=-0.82f;motion.fov[1]=0.79f;motion.fov[2]=0.8f;motion.fov[3]=-0.81f;
 double sum=0;auto start=std::chrono::steady_clock::now();
 for(int i=0;i<2000000;i++){
  motion.translation[0]=static_cast<float>(i%37)*0.01f;
  // A real alternating-eye renderer keeps a FOV for all draws of one frame.
  motion.fov[0]=(i/2000)%2?-0.79f:-0.82f;
  if(!run(p,m,motion,out))return 1;sum+=out[3];
 }
 double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 printf("camera iterations=2000000 ms=%.3f checksum=%.9f CPU-only\n",ms,sum);
}
