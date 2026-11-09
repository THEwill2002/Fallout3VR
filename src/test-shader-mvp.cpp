#define NOMINMAX
#include <windows.h>
#include "draw-camera.h"
#include <cstdio>
#define CHECK(x) do{if(!(x)){printf("FAIL line %u\n",__LINE__);return 1;}}while(0)
static std::string replace(std::string code,const char* old,const char* next){auto pos=code.find(old);if(pos==std::string::npos)std::abort();code.replace(pos,strlen(old),next);return code;}
int wmain(int argc,wchar_t** argv){
 CHECK(argc==2);FILE* file=nullptr;CHECK(!_wfopen_s(&file,argv[1],L"rb"));fseek(file,0,SEEK_END);long bytes=ftell(file);rewind(file);CHECK(bytes>0&&bytes<65536);
 std::vector<unsigned char> code(bytes);auto size=fread(code.data(),1,code.size(),file);fclose(file);CHECK(size==code.size());
 ID3DBlob* assembly=nullptr;CHECK(SUCCEEDED(D3DDisassemble(code.data(),code.size(),0,nullptr,&assembly))&&assembly);
 std::string real(static_cast<const char*>(assembly->GetBufferPointer()));assembly->Release();
 CHECK(real.find("WindMatrices")!=std::string::npos);CHECK(VerifiedMvpRegister(real.c_str())==0);CHECK(IdentifyShaderProfile(code.data(),static_cast<UINT>(code.size()))==0);
 // Mutate the captured path: each rejected case used to look superficially
 // like an MVP but would be unsafe to transform as a camera matrix.
 CHECK(VerifiedMvpRegister(replace(real,"mov oPos.xyz, r1","mul oPos.xyz, r1, c4.x").c_str())==-1);
 CHECK(VerifiedMvpRegister(replace(real,"dp4 r1.y, c1, r0","dp4 r1.y, c1, v0").c_str())==-1);
 CHECK(VerifiedMvpRegister(replace(real,"dp4 r1.y, c1, r0","add r0, r0, v0\n dp4 r1.y, c1, r0").c_str())==-1);
 CHECK(VerifiedMvpRegister(replace(real,"mov oPos.xyz, r1","mov oPos.xyz, r1.zyxw").c_str())==-1);
 CHECK(VerifiedMvpRegister(replace(real,"mov oPos.xyz, r1","mov_sat oPos.xyz, r1").c_str())==-1);
 CHECK(VerifiedMvpRegister((real+"\n mov oPos.w, c4.x").c_str())==-1);
 CHECK(VerifiedMvpRegister(replace(real,"def c4,","def c2,").c_str())==-1);
 CHECK(VerifiedMvpRegister(replace(real,"dp4 r1.x, c0, r0","if b0\n dp4 r1.x, c0, r0\n endif").c_str())==-1);
 CHECK(VerifiedMvpRegister(replace(real,"row_major float4x4 ModelViewProj;","float4x4 ModelViewProj;").c_str())==-1);
 // Positive: the output can be copied through more than one temporary,
 // including reordered execution, without changing its mathematical meaning.
 CHECK(VerifiedMvpRegister(replace(real,"mov oPos.xyz, r1","mov r3, r1\n mov oPos.xyz, r3").c_str())==0);
 const char* header="// row_major float4x4 ModelViewProj;\n// ModelViewProj c9 4\nvs_2_0\n";
 std::string direct=std::string(header)+"dp4 oPos.x, c9, v0\ndp4 oPos.y, c10, v0\ndp4 oPos.z, c11, v0\ndp4 oPos.w, c12, v0\n";
 CHECK(VerifiedMvpRegister(direct.c_str())==9);
 CHECK(VerifiedMvpRegister(replace(direct,"c12, v0","c12[a0.x], v0").c_str())==-1);
 CHECK(VerifiedMvpRegister(replace(direct,"c12, v0","c12, -v0").c_str())==-1);
 CHECK(VerifiedMvpRegister((direct+"def c10, 0, 0, 0, 0\n").c_str())==-1);
 CHECK(VerifiedMvpRegister(nullptr)==-1);
 puts("PASS actual F8 wind shader, indirect component copies, direct c9 grass; reject changed source/version, nonlinear/saturated/reordered output, constant override, conditional path, relative addressing and missing metadata.");return 0;
}
