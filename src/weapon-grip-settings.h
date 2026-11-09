#pragma once
#include <windows.h>
#include <cwchar>
// Load once per distinct mesh, never read the INI on every rendered frame.
// Hash is a render-mesh identity, not an engine form ID.
inline bool DefaultTwoHandWeapon(unsigned hash){
 switch(hash){
 case 0x119df17fu: // Minigun: Trever RC20 final F8, stride 72 / 402624 bytes.
 case 0x8be48400u:case 0x20586748u: // BB gun and previously captured rifle.
 case 0xa639b59eu:case 0x825ccbb1u:case 0x45a85ed2u:case 0x0ca57453u: // Four additional user-confirmed two-hand weapons, captures 1-5.
  return true;
 default:return false;
 }
}
class WeaponGripSettings {
 struct Entry {unsigned hash=0;bool enabled=false;};
 Entry entries[64]{};unsigned next=0;
 Entry& entry(unsigned hash,const wchar_t* path){
  for(auto& e:entries)if(e.hash==hash)return e;
  auto& e=entries[next++%64];e.hash=hash;
  wchar_t key[16];swprintf_s(key,L"%08x",hash);
  e.enabled=GetPrivateProfileIntW(L"TwoHandWeapons",key,DefaultTwoHandWeapon(hash)?1:0,path)!=0;return e;
 }
public:
 bool enabled(unsigned hash,const wchar_t* path){return hash&&entry(hash,path).enabled;}
 bool toggle(unsigned hash,const wchar_t* path){
  if(!hash)return false;auto& e=entry(hash,path);wchar_t key[16];swprintf_s(key,L"%08x",hash);
  if(!WritePrivateProfileStringW(L"TwoHandWeapons",key,e.enabled?L"0":L"1",path))return false;
  e.enabled=!e.enabled;return true;
 }
};
