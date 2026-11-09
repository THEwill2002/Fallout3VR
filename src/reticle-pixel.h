#pragma once
#include <cmath>
#include <algorithm>
inline int ReticlePixel(float uv,unsigned size){
 if(!size||size>16384||!std::isfinite(uv)||uv<0||uv>1)return -1;
 return (std::min)(static_cast<int>(uv*size),static_cast<int>(size)-1);
}
// Coverage at pixel centres; preserve the projected centre between pixels.
inline float ReticleCoverage(float dx,float dy){
 unsigned covered=0;
 for(int y=0;y<8;y++)for(int x=0;x<8;x++){
  float sx=dx+(x+0.5f)/8-0.5f,sy=dy+(y+0.5f)/8-0.5f;
  float r2=sx*sx+sy*sy;if(r2>=9&&r2<=18)++covered;
 }
 return covered/64.0f;
}
inline void DrawReticle(unsigned char* pixels,unsigned width,unsigned height,const float uv[2]){
 if(!pixels||!uv||ReticlePixel(uv[0],width)<0||ReticlePixel(uv[1],height)<0)return;
 float cx=uv[0]*width-0.5f,cy=uv[1]*height-0.5f;
 int bx=static_cast<int>(std::floor(cx)),by=static_cast<int>(std::floor(cy));
 for(int y=by-5;y<=by+5;y++)for(int x=bx-5;x<=bx+5;x++){
  if(x<0||y<0||x>=static_cast<int>(width)||y>=static_cast<int>(height))continue;
  float a=ReticleCoverage(x-cx,y-cy);if(a<=0)continue;
  auto p=pixels+(static_cast<size_t>(y)*width+x)*4;
  const float color[3]={0,220,255};
  for(int c=0;c<3;c++)p[c]=static_cast<unsigned char>(p[c]*(1-a)+color[c]*a+0.5f);
  p[3]=255;
 }
}

