#include "pistol-alignment.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <iterator>
#include <cstdio>
#include <algorithm>
#include <string>
int wmain(int argc,wchar_t** argv){
 namespace fs=std::filesystem;unsigned count=0;float maxBefore=0,maxAfter=0;
 for(int a=1;a<argc;a++)for(const auto& file:fs::directory_iterator(argv[a])){
  auto name=file.path().filename().wstring();if(name.find(L"Fallout3VR-state-")!=0||file.path().extension()!=L".bin")continue;
  unsigned id=0,index=0;if(swscanf_s(name.c_str(),L"Fallout3VR-state-%u-%u-",&id,&index)!=2)continue;
  auto draw=file.path().parent_path()/(L"Fallout3VR-draw-"+std::to_wstring(id)+L"-"+std::to_wstring(index)+L".txt");
  std::ifstream textFile(draw);std::string text((std::istreambuf_iterator<char>(textFile)),{});
  if(text.find("meshFingerprint=3197a7b0 meshBytes=74664")==std::string::npos)continue;
  std::ifstream input(file.path(),std::ios::binary);std::vector<char> bytes((std::istreambuf_iterator<char>(input)),{});if(bytes.size()!=4284)return 1;
  float p[16],m[16];memcpy(p,bytes.data()+60,64);memcpy(m,bytes.data()+188,64);
  if(p[5]<2.2f)continue;
  float inverse[9];if(!PistolFrameInverse(m,p,inverse))return 2;
  float barrel[3]={(m[0]-p[8]*m[12])/p[0],(m[4]-p[9]*m[12])/p[5],m[12]};
  float n=std::sqrt(barrel[0]*barrel[0]+barrel[1]*barrel[1]+barrel[2]*barrel[2]);for(float& v:barrel)v/=n;
  maxBefore=std::max(maxBefore,std::acos(std::clamp(barrel[2],-1.f,1.f))*57.2957795f);
  for(float angle:{0.f,.4f,-1.2f,2.4f}){
   float c=std::cos(angle),s=std::sin(angle),r[9]={c,0,s,0,1,0,-s,0,c},previous[9];memcpy(previous,r,sizeof(r));
   float pivot[3]={4,-12,20},translation[3]={12,-14,5},original[3];memcpy(original,translation,sizeof(original));
   AlignPistolAboutGrip(inverse,pivot,r,translation);
   float result[3]{};
   for(int row=0;row<3;row++){
    float anchor=-translation[row],oldAnchor=-original[row];
    for(int k=0;k<3;k++){result[row]+=r[row*3+k]*barrel[k];anchor+=r[row*3+k]*pivot[k];oldAnchor+=previous[row*3+k]*pivot[k];}
    float error=std::fabs(result[row]-previous[row*3+2]);maxAfter=std::max(maxAfter,error);
    if(error>.00001f||std::fabs(anchor-oldAnchor)>.00002f)return 3;
   }
  }
  float rejected[9];p[0]=0;if(PistolFrameInverse(m,p,rejected))return 4;++count;
 }
 printf("Pistol captures=%u native axis error up to %.4f degrees; corrected axis component error %.9f, grip anchor unchanged, four controller headings.\n",count,maxBefore,maxAfter);
 return count?0:5;
}
