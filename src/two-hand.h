#pragma once
#include <cmath>
#include <cstring>
struct TwoHandGrip {
 bool held=false,pressedBefore=false,armed=true;unsigned weapon=0;float capturedSupport[3]{};
 bool update(bool allowed,bool pressed,unsigned id,const float* right,const float* left,const float* nativeVector,float matrix[9]){
  float source[3]{},target[3]{},distance=0,ns=0,nt=0;
  const float* support=held&&weapon==id?capturedSupport:nativeVector;
  for(int r=0;r<3;r++){for(int k=0;k<3;k++)source[r]+=matrix[r*3+k]*support[k];target[r]=left[r]-right[r];distance+=(target[r]-source[r])*(target[r]-source[r]);ns+=source[r]*source[r];nt+=target[r]*target[r];}
  if(!allowed){held=false;armed=false;pressedBefore=pressed;weapon=id;return false;}
  if(weapon&&weapon!=id&&pressed)armed=false;
  if(!pressed)armed=true;
  if(!pressed||weapon!=id)held=false;
  if(!held&&armed&&pressed&&distance<10.5f*10.5f){memcpy(capturedSupport,nativeVector,sizeof(capturedSupport));held=true;}
  pressedBefore=pressed;weapon=id;
  if(!held)return false;
  if(!std::isfinite(ns)||!std::isfinite(nt)||ns<16||nt<16||nt>105*105){held=false;armed=false;return false;}
  ns=std::sqrt(ns);nt=std::sqrt(nt);
  // Release after 30 cm radial separation from the native support point.
  // A wider release radius than the 15 cm attach radius avoids chatter.
  if(std::fabs(nt-ns)>21.f){held=false;armed=false;return false;}
  for(int i=0;i<3;i++){source[i]/=ns;target[i]/=nt;}
  float dot=0;for(int i=0;i<3;i++)dot+=source[i]*target[i];
  if(dot<-.95f){held=false;armed=false;return false;}
  float v[3]={source[1]*target[2]-source[2]*target[1],source[2]*target[0]-source[0]*target[2],source[0]*target[1]-source[1]*target[0]};
  float k[9]={0,-v[2],v[1],v[2],0,-v[0],-v[1],v[0],0},swing[9]{},out[9]{};
  for(int r=0;r<3;r++)for(int c=0;c<3;c++){swing[r*3+c]=(r==c?1.f:0.f)+k[r*3+c];for(int j=0;j<3;j++)swing[r*3+c]+=k[r*3+j]*k[j*3+c]/(1+dot);}
  for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int j=0;j<3;j++)out[r*3+c]+=swing[r*3+j]*matrix[j*3+c];
  memcpy(matrix,out,sizeof(out));return true;
 }
};
