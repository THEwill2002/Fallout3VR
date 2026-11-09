#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <vector>
#include <cstring>
inline bool KnownFalloutHost(const wchar_t* explicitPath=nullptr) {
 wchar_t name[32768];DWORD length=GetModuleFileNameW(nullptr,name,32768);
 if(!length||length>=32768)return false;
 HANDLE f=CreateFileW(explicitPath?explicitPath:name,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(f==INVALID_HANDLE_VALUE)return false;
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
 bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0;
 DWORD size=0,returned=0;
 if(ok)ok=BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof(size),&returned,0)>=0;
 std::vector<UCHAR> object(size);
 if(ok)ok=BCryptCreateHash(alg,&hash,object.data(),size,nullptr,0,0)>=0;
 UCHAR buffer[65536];DWORD read=0;
 while(ok) {
  if(!ReadFile(f,buffer,sizeof(buffer),&read,nullptr)){ok=false;break;}
  if(!read)break;
  ok=BCryptHashData(hash,buffer,read,0)>=0;
 }
 UCHAR digest[32];
 if(ok)ok=BCryptFinishHash(hash,digest,sizeof(digest),0)>=0;
 static const UCHAR expected[32]={0xC3,0xF9,0x7C,0x22,0x55,0xFA,0x04,0x1A,0x85,0x1C,0x17,0xCF,0x37,0x2D,0x69,0xAA,0xAD,0xD8,0x69,0x4E,0x2D,0xC4,0x23,0x0B,0xA5,0x56,0x00,0x1B,0xBF,0xBD,0x2F,0x3E};
 if(ok)ok=memcmp(digest,expected,32)==0;
 if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);CloseHandle(f);return ok;
}
