#include "reticle-math.h"
#include "reticle-pixel.h"
#include <cstdio>
#include <limits>
int main(){
 if(ReticlePixel(0.5f,512)!=256||ReticlePixel(0.75f,512)!=384||ReticlePixel(0,512)!=0||ReticlePixel(1,512)!=511||ReticlePixel(-1,512)!=-1)return 8;
 for(int i=0;i<512;i++)if(ReticlePixel((i+0.5f)/512,512)!=i)return 9;
 puts("PASS: every pixel centre round-trips without upper-left bias; edges clamped.");
 // Verify subpixel centres through the intensity centroid on a blank image.
 for(float cx: {15.0f,15.25f,15.5f,15.75f}){
  unsigned char image[32*32*4]{};float pos[2]={(cx+0.5f)/32,16.25f/32};
  DrawReticle(image,32,32,pos);double weight=0,sx=0,sy=0;
  for(int y=0;y<32;y++)for(int x=0;x<32;x++){
   double w=image[(y*32+x)*4+2];weight+=w;sx+=w*x;sy+=w*y;
  }
  if(weight<=0||std::fabs(sx/weight-cx)>0.04||std::fabs(sy/weight-15.75)>0.04)return 11;
 }
 puts("PASS: subpixel ring centroid follows projected position within 0.04 pixel.");
 float view[16]{};view[0]=view[5]=view[10]=view[15]=1;
 float ray[3]={0,0,1},mapped[2],expected[2];CameraMotion motion;motion.translation[0]=2;motion.translation[1]=motion.translation[2]=0;
 motion.fov[0]=motion.fov[3]=-0.8f;motion.fov[1]=motion.fov[2]=0.8f;
 float point[3]={-2,0,74};
 if(!ProjectSelectedRay(ray,74,view,motion,mapped)||!ProjectAimPoint(point,motion.fov,expected)||std::fabs(mapped[0]-expected[0])>0.000001)return 6;
 if(ProjectSelectedRay(ray,1000,view,motion,mapped)||ProjectSelectedRay(ray,0,view,motion,mapped))return 7;
 float delta[3]={1,-0.5f,0};float shifted[3]={-1,-0.5f,74};
 if(!ProjectSelectedRay(ray,74,view,motion,mapped,delta)||!ProjectAimPoint(shifted,motion.fov,expected)||std::fabs(mapped[0]-expected[0])>0.000001||std::fabs(mapped[1]-expected[1])>0.000001)return 10;
 puts("PASS: selected ray to eye projection, eye translation and invalid/out-of-range distance.");
 float fov[4]={-0.9f,0.7f,0.8f,-0.75f},uv[2];
 float left[3]={0.032f,0,2},right[3]={-0.032f,0,2},a[2],b[2];
 if(!ProjectAimPoint(left,fov,a)||!ProjectAimPoint(right,fov,b)||a[0]<=b[0])return 1;
 double l=std::tan(fov[0]),r=std::tan(fov[1]);
 if(std::fabs((l+a[0]*(r-l))*2-0.032)>0.00001)return 2;
 if(std::fabs((l+b[0]*(r-l))*2+0.032)>0.00001)return 3;
 float behind[3]={0,0,-1},outside[3]={100,0,1};
 if(ProjectAimPoint(behind,fov,uv)||ProjectAimPoint(outside,fov,uv))return 4;
 left[0]=std::numeric_limits<float>::quiet_NaN();if(ProjectAimPoint(left,fov,uv))return 5;
 puts("PASS: asymmetric eye projections converge on the same supplied point; behind/offscreen/nonfinite rejected. No engine raycast implemented.");
}



