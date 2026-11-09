#define NOMINMAX
#include <windows.h>
#include "pipboy-hand.h"
#include "left-free-pose.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <string>
namespace fs=std::filesystem;
static std::vector<unsigned char> read(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
struct Buffer {void** table;std::vector<unsigned char> data;};
static Buffer* active=nullptr;static UINT stride=0;static float constants[1024];
static ULONG WINAPI ref(void*){return 1;}
static HRESULT WINAPI lock(Buffer* b,UINT,UINT,void** p,DWORD){*p=b->data.data();return S_OK;}
static HRESULT WINAPI unlock(Buffer*){return S_OK;}
static HRESULT WINAPI desc(Buffer* b,D3DVERTEXBUFFER_DESC* d){*d={};d->Size=static_cast<UINT>(b->data.size());return S_OK;}
static HRESULT WINAPI stream(IDirect3DDevice9*,UINT,IDirect3DVertexBuffer9** b,UINT* off,UINT* s){*b=reinterpret_cast<IDirect3DVertexBuffer9*>(active);*off=0;*s=stride;return S_OK;}
static HRESULT WINAPI getConstants(IDirect3DDevice9*,UINT r,float* p,UINT n){memcpy(p,constants+r*4,n*16);return S_OK;}
int wmain(int argc,wchar_t** argv){
 setvbuf(stdout,nullptr,_IONBF,0);SetErrorMode(SEM_NOGPFAULTERRORBOX);if(argc<2||argc>3)return 1;fs::path cap(argv[1]);std::vector<std::pair<unsigned,fs::path>> files;
 for(const auto& file:fs::directory_iterator(cap)){unsigned id=0,index=0;if(swscanf_s(file.path().filename().c_str(),L"Fallout3VR-mesh-%u-%u.bin",&id,&index)==2)files.push_back({index,file.path()});}
 std::sort(files.begin(),files.end());std::vector<Buffer> buffers;buffers.reserve(files.size()*2);
 void* bt[14]{};bt[1]=reinterpret_cast<void*>(&ref);bt[2]=reinterpret_cast<void*>(&ref);bt[11]=reinterpret_cast<void*>(&lock);bt[12]=reinterpret_cast<void*>(&unlock);bt[13]=reinterpret_cast<void*>(&desc);
 void* dt[119]{};dt[101]=reinterpret_cast<void*>(&stream);dt[95]=reinterpret_cast<void*>(&getConstants);struct Device{void** table;} device{dt};auto d=reinterpret_cast<IDirect3DDevice9*>(&device);
 auto state=[&](const fs::path& path){auto stem=path.stem().wstring();stem.replace(stem.find(L"mesh"),4,L"state");for(const auto& f:fs::directory_iterator(cap))if(f.path().filename().wstring().find(stem+L"-")==0)return read(f.path());return std::vector<unsigned char>{};};
 float target[9]={1,0,0,0,1,0,0,0,1},palm[3]{},basis[9]{};bool gloveReady=false;LeftHandMesh recordedGlove;float gloveP[16]{},gloveC[1024]{};unsigned consistencyChecks=0;
 for(const auto& item:files)if(fs::file_size(item.second)==46112){auto bytes=read(item.second),s=state(item.second);if(s.size()!=4284)continue;LeftHandMesh glove;if(!glove.decode(bytes.data(),static_cast<unsigned>(bytes.size())))continue;float p[16];memcpy(p,s.data()+60,64);memcpy(constants,s.data()+188,4096);gloveReady=glove.centre(constants+176,constants+4,p,palm)&&glove.orientation(constants+176,constants+4,p,target,basis);recordedGlove=glove;memcpy(gloveP,p,sizeof(p));memcpy(gloveC,constants,sizeof(constants));break;}
 if(!gloveReady)return 2;unsigned matched=0,right=0;float maxPoint=0,maxBasis=0;
 // Validate the locally captured free-pose palettes against these native MVPs.
 LeftFreePose neutral;bool checkNeutral=neutral.load(L"work/Fallout3VR-left-freepose.bin");unsigned neutralChecks=0;
 for(int pass=0;pass<2;pass++){PipboyCache().beginFrame(); for(const auto& item:files){auto s=state(item.second);if(s.size()!=4284)continue;auto textPath=item.second;textPath.replace_filename(item.second.filename().wstring().replace(11,4,L"draw"));textPath.replace_extension(L".txt");std::ifstream textFile(textPath);std::string text((std::istreambuf_iterator<char>(textFile)),{});auto at=text.find("stride=");if(at==std::string::npos)continue;stride=static_cast<UINT>(std::stoul(text.substr(at+7)));
  buffers.push_back({bt,read(item.second)});active=&buffers.back();memcpy(constants,s.data()+188,4096);float p[16];memcpy(p,s.data()+60,64);
  if(stride==88){LeftHandMesh mesh;if(mesh.decode(active->data.data(),static_cast<unsigned>(active->data.size()))){PipboyCache().observeLeft(mesh,constants+176,constants+4,p);const float* pose=neutral.get(mesh);if(pose){float point[3],rot[9];if(!mesh.centre(pose,constants+4,p,point)||!mesh.orientation(pose,constants+4,p,target,rot)){PipboyCache().clear();return 6;}++neutralChecks;}}PipboyCache().observeRight(d,constants+4,p);if((active->data.size()==58256||active->data.size()==68640)&&RightPalm().valid)++right;continue;}
  if(stride==72)PipboyCache().observeWeapon(d);
  float centre[3],rotation[9];if(!PipboyCache().transform(d,constants,p,target,centre,rotation))continue;
  if(pass==1&&active->data.size()==159696){
   // Between the depth and lighting draws, a moving glove updates calibration.
   // The same housing MUST still generate identical vertices in this frame.
   float moved[216];memcpy(moved,gloveC+176,sizeof(moved));for(unsigned b=0;b<18;b++)moved[b*12+3]+=3.f;
   PipboyCache().observeLeft(recordedGlove,moved,gloveC+4,gloveP);
   float secondPoint[3],secondBasis[9];
   if(!PipboyCache().transform(d,constants,p,target,secondPoint,secondBasis)||memcmp(centre,secondPoint,sizeof(centre))||memcmp(rotation,secondBasis,sizeof(rotation))){puts("FAIL: Pip-Boy lighting pass changed the housing transform mid-frame");PipboyCache().clear();return 8;}
   ++consistencyChecks;
  }
  if(pass==0)continue; for(int i=0;i<3;i++)if(std::fabs(centre[i]-palm[i])>.2f){printf("anchor failure index=%u axis=%d got=%f expected=%f\n",item.first,i,centre[i],palm[i]);PipboyCache().clear();return 3;}
  for(int i=0;i<9;i++)if(std::fabs(rotation[i]-basis[i])>.035f){printf("basis failure index=%u\n",item.first);PipboyCache().clear();return 4;}
  for(int i=0;i<3;i++)maxPoint=std::max(maxPoint,std::fabs(centre[i]-palm[i]));for(int i=0;i<9;i++)maxBasis=std::max(maxBasis,std::fabs(rotation[i]-basis[i]));++matched;
 }
 } if(argc==3&&SupportPalm().weapon!=wcstoul(argv[2],nullptr,16)){printf("weapon mismatch got=%08x\n",SupportPalm().weapon);PipboyCache().clear();return 7;}
 if(!consistencyChecks){PipboyCache().clear();return 9;}printf("PASS: moving-glove multipass checks=%u\n",consistencyChecks);
 PipboyCache().clear();printf("PASS: Pip-Boy parts=%u right palm=%u point=%f basis=%f neutral=%u\n",matched,right,maxPoint,maxBasis,neutralChecks);return matched>=13&&right&&(!checkNeutral||neutralChecks>=4)?0:5;
}

