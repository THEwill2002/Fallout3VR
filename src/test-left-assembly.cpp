#define NOMINMAX
#include <windows.h>
#include "left-hand.h"
#include <cstdio>
static std::vector<unsigned char> read(const wchar_t* path){
 FILE* f=nullptr;if(_wfopen_s(&f,path,L"rb"))return {};
 fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
 if(n<=0||n>65536){fclose(f);return {};}
 std::vector<unsigned char> b(n);size_t got=fread(b.data(),1,b.size(),f);fclose(f);if(got!=b.size())return {};return b;
}
int wmain(int argc,wchar_t** argv){
 if(argc!=4&&argc!=6)return 1;
 auto bytes=read(argv[1]),gs=read(argv[2]),fs=read(argv[3]);
 LeftHandMesh glove,finger;
 if(!glove.decode(bytes.data(),static_cast<unsigned>(bytes.size()))||!glove.glove||!glove.fingertipAnchor(finger))return 2;
 if(gs.size()!=4284||fs.size()!=4284)return 3;
 float gp[16],fp[16],gc[1024],fc[1024];
 memcpy(gp,gs.data()+60,sizeof(gp));memcpy(fp,fs.data()+60,sizeof(fp));
 memcpy(gc,gs.data()+188,sizeof(gc));memcpy(fc,fs.data()+188,sizeof(fc));
 float a[3],b[3];if(!glove.centre(gc+176,gc+4,gp,a)||!finger.centre(fc+176,fc+4,fp,b))return 4;
 for(int i=0;i<3;i++)if(std::fabs(a[i]-b[i])>0.001f)return 5;
 const float targetBasis[9]={1,0,0,0,1,0,0,0,1};float gr[9],fr[9];
 if(!glove.orientation(gc+176,gc+4,gp,targetBasis,gr)||!finger.orientation(fc+176,fc+4,fp,targetBasis,fr))return 12;
 for(int i=0;i<9;i++)if(std::fabs(gr[i]-fr[i])>0.001f)return 13;
 for(int i=0;i<3;i++)for(int j=0;j<3;j++){float dot=0;for(int k=0;k<3;k++)dot+=gr[i*3+k]*gr[j*3+k];if(std::fabs(dot-(i==j?1.f:0.f))>0.0001f)return 14;}
 float det=gr[0]*(gr[4]*gr[8]-gr[5]*gr[7])-gr[1]*(gr[3]*gr[8]-gr[5]*gr[6])+gr[2]*(gr[3]*gr[7]-gr[4]*gr[6]);if(std::fabs(det-1)>0.0001f)return 15;
 if(argc==6){
  auto sb=read(argv[4]),ss=read(argv[5]);LeftHandMesh sleeve;
  if(ss.size()!=4284||!sleeve.decode(sb.data(),static_cast<unsigned>(sb.size()))||!sleeve.sleeve)return 8;
  float sp[16],sc[1024],centre[3];memcpy(sp,ss.data()+60,sizeof(sp));memcpy(sc,ss.data()+188,sizeof(sc));
  if(!sleeve.centre(sc+176,sc+4,sp,centre))return 9;
  for(int i=0;i<3;i++)if(std::fabs(centre[i]-a[i])>(sleeve.arm?0.15f:0.01f))return 10;
  float sr[9];if(!sleeve.orientation(sc+176,sc+4,sp,targetBasis,sr))return 16;
  for(int i=0;i<9;i++)if(std::fabs(sr[i]-gr[i])>(sleeve.arm?0.025f:0.001f))return 17;
  sb[0]^=1;LeftHandMesh bad;if(bad.decode(sb.data(),static_cast<unsigned>(sb.size())))return 11;
  puts("PASS: captured garment uses glove palm anchor/basis within its calibrated tolerance; altered garment rejected.");
 }
 // Both draws must use exactly the same translation under full hand rotations.
 // Independent per-mesh centroids would pull the fingertips into the glove.
 float target[3]={-20,-15,35};
 for(float angle:{0.f,1.5707963f,3.14159265f,-1.5707963f}){
  float r[9]={std::cos(angle),0,std::sin(angle),0,1,0,-std::sin(angle),0,std::cos(angle)},ao[3],bo[3];
  LeftHandOffset(a,target,r,ao);LeftHandOffset(b,target,r,bo);
  for(int i=0;i<3;i++)if(std::fabs(ao[i]-bo[i])>0.001f)return 6;
 }
 bytes[0]^=1;LeftHandMesh invalid;if(invalid.decode(bytes.data(),static_cast<unsigned>(bytes.size())))return 7;
 puts("PASS: captured glove/fingertip palettes share one palm anchor and rigid transform; altered geometry rejected. CPU only.");return 0;
}
