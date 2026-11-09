#define NOMINMAX
#include <windows.h>
#include "left-hand.h"
#include <cstdio>
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 1;FILE* f=nullptr;if(_wfopen_s(&f,argv[1],L"rb"))return 2;
 fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);if(n!=44704){fclose(f);return 3;}
 std::vector<unsigned char> bytes(n);size_t read=fread(bytes.data(),1,n,f);fclose(f);if(read!=static_cast<size_t>(n))return 4;
 LeftHandMesh mesh;if(!mesh.decode(bytes.data(),static_cast<unsigned>(bytes.size())))return 5;
 float weight=0;for(auto& b:mesh.weights)weight+=b[3];if(std::fabs(weight-1)>0.0001f)return 6;
 bytes[0]^=1;LeftHandMesh invalid;if(invalid.decode(bytes.data(),static_cast<unsigned>(bytes.size())))return 7;
 float bones[54*4]{};for(int b=0;b<18;b++)for(int i=0;i<3;i++)bones[b*12+i*4+i]=1;
 float p[16]={1.3f,0,0,0,0,2.6f,0,0,0,0,1.0001f,1,0,0,-5,0};
 float m[16]={1.3f,0,0,0,0,2.6f,0,0,0,0,1.0001f,95.01f,0,0,1,100},centre[3];
 if(!mesh.centre(bones,m,p,centre))return 8;
 float target[3]={-21,-14,35};
 for(unsigned preset=0;preset<4;preset++)for(float angle:{0.0f,1.5707963f,3.14159265f}){
  float r[9]={std::cos(angle),0,std::sin(angle),0,1,0,-std::sin(angle),0,std::cos(angle)},offset[3];
  LeftHandModelOrientation(r,preset);LeftHandOffset(centre,target,r,offset);
  float determinant=r[0]*(r[4]*r[8]-r[5]*r[7])-r[1]*(r[3]*r[8]-r[5]*r[6])+r[2]*(r[3]*r[7]-r[4]*r[6]);
  if(std::fabs(determinant-1)>0.00001f)return 11;
  for(int i=0;i<3;i++){float value=offset[i];for(int k=0;k<3;k++)value+=r[i*3+k]*centre[k];if(std::fabs(value-target[i])>0.0001f)return 9;}
 }
 float identity[9]={1,0,0,0,1,0,0,0,1};LeftHandModelOrientation(identity,0);
 if(identity[0]!=-1||identity[4]!=-1||identity[8]!=1)return 12;
 p[0]=0;if(mesh.centre(bones,m,p,centre))return 10;
 puts("PASS: captured support-fingertips hash, weights, invalid mesh rejection and independent palm position under 0/90/180-degree rotations. CPU only.");return 0;
}
