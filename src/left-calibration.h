#pragma once
#include <cmath>
#include <cstring>
#include <cstdio>
#include <string>
struct LeftCalibration {
 float correction[9]{1,0,0,0,1,0,0,0,1},first[9]{};
 bool pending=false;unsigned generation=0;
 void modelDefault(){
  // Model-to-grip orientation baseline validated on the development Quest 3.
  // No controller position, captured mesh or per-user file is included.
  const float baseline[9]={.1992257f,.7021197f,-.6836204f,.6517418f,-.6158894f,-.4426205f,-.7318071f,-.3573627f,-.5803019f};
  memcpy(correction,baseline,sizeof(baseline));pending=false;
 }
 static bool valid(const float* m){
  for(int r=0;r<3;r++)for(int c=0;c<3;c++){float d=0;for(int k=0;k<3;k++)d+=m[r*3+k]*m[c*3+k];if(!std::isfinite(d)||std::fabs(d-(r==c?1.f:0.f))>.002f)return false;}
  float d=m[0]*(m[4]*m[8]-m[5]*m[7])-m[1]*(m[3]*m[8]-m[5]*m[6])+m[2]*(m[3]*m[7]-m[4]*m[6]);return std::fabs(d-1)<.002f;
 }
 void apply(float* m)const{float out[9]{};for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int k=0;k<3;k++)out[r*3+c]+=m[r*3+k]*correction[k*3+c];memcpy(m,out,sizeof(out));}
 int sample(const float* m,unsigned gen){
  if(!valid(m))return 0;
  if(!pending||generation!=gen){memcpy(first,m,sizeof(first));generation=gen;pending=true;return 1;}
  float desired[9],next[9]{};memcpy(desired,m,sizeof(desired));apply(desired);
  for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int k=0;k<3;k++)next[r*3+c]+=first[k*3+r]*desired[k*3+c];
  if(!valid(next)){pending=false;return 0;}memcpy(correction,next,sizeof(next));pending=false;return 2;
 }
 bool load(const std::wstring& path){
  FILE* f=nullptr;if(_wfopen_s(&f,path.c_str(),L"rb"))return false;
  unsigned magic=0;float m[9];bool ok=fread(&magic,4,1,f)==1&&magic==0x31434c46&&fread(m,sizeof(m),1,f)==1&&fgetc(f)==EOF&&valid(m);fclose(f);
  if(ok)memcpy(correction,m,sizeof(m));return ok;
 }
 bool save(const std::wstring& path)const{
  const auto temp=path+L".tmp";FILE* f=nullptr;if(_wfopen_s(&f,temp.c_str(),L"wb"))return false;
  unsigned magic=0x31434c46;bool ok=fwrite(&magic,4,1,f)==1&&fwrite(correction,sizeof(correction),1,f)==1;int closed=fclose(f);
  return ok&&closed==0&&MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
 }
};
