#include "aim-input.h"
#include <cstdio>
#include <limits>
int main(){
 AimInput aim;SharedPose p{};p.orientation[3]=1;LONG x=0,y=0;
 if(aim.step(p,1000,x,y))return 1;
 p.orientation[1]=-std::sin(0.01f);p.orientation[3]=std::cos(0.01f);
 if(!aim.step(p,1020,x,y)||x<9||x>10||y)return 2;
 if(aim.step(p,1040,x,y))return 3;
 p.orientation[1]=0;p.orientation[0]=std::sin(0.01f);
 if(!aim.step(p,1060,x,y)||y>-9)return 4;
 p.orientation[0]=std::numeric_limits<float>::quiet_NaN();
 if(aim.step(p,1080,x,y))return 5;
 p.orientation[0]=0;p.orientation[3]=1;
 if(aim.step(p,1100,x,y))return 6;
 p.orientation[1]=-std::sin(0.5f);p.orientation[3]=std::cos(0.5f);
 if(aim.step(p,1120,x,y))return 7;
 p.orientation[1]=0;p.orientation[3]=1;
 if(aim.step(p,1500,x,y))return 8;
 aim.reset();if(aim.step(p,1520,x,y))return 9;
 aim.reset();p=SharedPose{};aim.step(p,2000,x,y,0.6f);
 p.orientation[0]=std::sin(0.15f);p.orientation[3]=std::cos(0.15f);
 if(!aim.step(p,2020,x,y,0.6f)||y>-149||y<-151)return 10;
 puts("PASS: controller 17-degree pitch movement is preserved instead of dropped.");
 for(int sign : {-1,1}){
  aim.reset();int sumY=0;
  for(int degree=70;degree<=110;degree++){
   float angle=sign*degree*3.14159265359f/180;
   p=SharedPose{};p.orientation[0]=std::sin(angle/2);p.orientation[3]=std::cos(angle/2);
   aim.step(p,3000+(degree-70)*20,x,y,0.6f,true);
   if(x!=0||std::abs(y)>10||sign*y>0)return 11;
   sumY+=y;
  }
  if(std::abs(sumY)<345||std::abs(sumY)>350)return 12;
 }
 puts("PASS: continuous controller pitch crosses both vertical poles without heading jump or pitch reversal.");
 puts("PASS: mouse-look directions, stationary pose, invalid pose, discontinuity, stale interval and reset; no OS input emitted.");
}

