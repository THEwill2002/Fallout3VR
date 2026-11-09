#include "controller-keys.h"
#include "weapon-grip-settings.h"
#include <cstdio>
#include <initializer_list>
int wmain(int argc,wchar_t** argv){
 auto key=ParseControlBinding(L"0011FF13");if(key.scan!=0x11||key.extended)return 1;
 key=ParseControlBinding(L"00c8FF13");if(key.scan!=0x48||!key.extended)return 2;
 for(const wchar_t* invalid : {L"00FF0011",L"0000FFFF",L"1001FFFF",L"00C5FFFF",L"0011FF1Z",L"0011",L"0011FF130",L""})if(ParseControlBinding(invalid).scan)return 3;
 ControllerKeys keys;int downs=0,ups=0;
 if(keys.bindings[9].scan!=0x1c||keys.bindings[9].extended)return 20;
 for(unsigned i=10;i<14;i++)if(!keys.bindings[i].extended)return 21;
 if(keys.bindings[8].scan!=0x1d)return 18;
 if(keys.bindings[7].scan!=0x39||keys.bindings[7].extended)return 14;
 auto emit=[&](ScanBinding k,bool down){if(!k.scan)return false;if(down)++downs;else ++ups;return true;};
 keys.bindings[3]=keys.bindings[0];
 if(!keys.send(0,true,emit)||!keys.send(3,true,emit)||downs!=1)return 4;
 if(!keys.send(0,false,emit)||ups)return 5;
 if(keys.send(3,false,[](ScanBinding,bool){return false;}))return 6;
 if(!keys.send(3,false,emit)||ups!=1)return 7;
 keys.bindings[0]={};if(keys.send(0,true,emit)||downs!=1)return 8;
 keys.bindings[0]={0x48,true};keys.bindings[3]={0x48,false};
 if(!keys.send(0,true,emit)||!keys.send(3,true,emit)||downs!=3)return 9;
 if(!keys.send(0,false,emit)||!keys.send(3,false,emit)||ups!=3)return 10;
 {
  ControllerKeys chords;unsigned events[4]{},count=0;
  auto record=[&](ScanBinding k,bool down){if(count>=4)return false;events[count++]=k.scan|(down?0x100u:0u);return true;};
  if(!chords.send(14,true,record)||!chords.send(12,true,record)||!chords.send(12,false,record)||!chords.send(14,false,record))return 22;
  if(count!=4||events[0]!=0x12a||events[1]!=0x14b||events[2]!=0x4b||events[3]!=0x2a)return 23;
 }
 {
  ControllerKeys zoom;unsigned count=0;
  auto check=[&](ScanBinding k,bool){if(!k.extended||(k.scan!=0x49&&k.scan!=0x51))return false;++count;return true;};
  if(!zoom.send(19,true,check)||!zoom.send(19,false,check)||!zoom.send(20,true,check)||!zoom.send(20,false,check)||count!=4)return 24;
  if(zoom.send(21,true,check))return 25;
 }
 wchar_t folder[MAX_PATH],path[MAX_PATH];
 if(!GetTempPathW(MAX_PATH,folder)||!GetTempFileNameW(folder,L"vrk",0,path))return 11;
 if(!WritePrivateProfileStringW(L"Controls",L"Forward",L"00C8FF13",path)||
    !WritePrivateProfileStringW(L"Controls",L"Activate",L"00FF0011",path)||
    !WritePrivateProfileStringW(L"Controls",L"Slide Right",L"bad",path)||
    !WritePrivateProfileStringW(L"Controls",L"Jump",L"002CFFFF",path)||
    !WritePrivateProfileStringW(L"Controls",L"Crouch/Sneak",L"002EFFFF",path))return 12;
 ControllerKeys loaded;loaded.load(path);DeleteFileW(path);
 if(loaded.bindings[8].scan!=0x2e)return 19;
 if(loaded.bindings[7].scan!=0x2c)return 15;
 loaded.bindings[7]=loaded.bindings[1];int events=0;
 auto shared=[&](ScanBinding,bool){++events;return true;};
 if(!loaded.send(1,true,shared)||!loaded.send(7,true,shared)||events!=1)return 16;
 if(!loaded.send(1,false,shared)||events!=1||!loaded.send(7,false,shared)||events!=2)return 17;
 if(loaded.bindings[3].scan!=0x48||!loaded.bindings[3].extended||loaded.bindings[0].scan||loaded.bindings[6].scan||loaded.bindings[1].scan!=0x13)return 13;
 puts("PASS: preference decoding, extended keys, missing defaults, malformed/unbound disabling, shared-key ownership and failed-release retry. No OS input emitted.");
 if(argc==2){ControllerKeys actual;actual.load(argv[1]);for(unsigned i=0;i<7;i++)printf("PREF_KEY action=%u scan=%u extended=%u\n",i,actual.bindings[i].scan,actual.bindings[i].extended?1:0);}
 {
  wchar_t dir[MAX_PATH],settings[MAX_PATH];
  if(!GetTempPathW(MAX_PATH,dir)||!GetTempFileNameW(dir,L"vgr",0,settings))return 26;
  WeaponGripSettings profiles;
  bool ok=profiles.enabled(0x20586748u,settings)&&profiles.enabled(0x8be48400u,settings)&&!profiles.enabled(123,settings)&&!profiles.toggle(0,settings);
  for(unsigned hash:{0xa639b59eu,0x825ccbb1u,0x45a85ed2u,0x0ca57453u}){
   ok=ok&&profiles.enabled(hash,settings)&&profiles.toggle(hash,settings);
   WeaponGripSettings reloaded;ok=ok&&!reloaded.enabled(hash,settings);
  }
  ok=ok&&!profiles.enabled(0x1ca6bcb8u,settings); // Last capture was water, not confirmation of a two-hand weapon.
  ok=ok&&profiles.toggle(123,settings)&&profiles.enabled(123,settings)&&!profiles.enabled(124,settings);
  ok=ok&&profiles.toggle(0x20586748u,settings);
  WeaponGripSettings restored;ok=ok&&!restored.enabled(0x20586748u,settings);ok=ok&&restored.enabled(123,settings);
  ok=ok&&restored.toggle(123,settings)&&!restored.enabled(123,settings);
  WeaponGripSettings disabled;ok=ok&&!disabled.enabled(123,settings);
  DeleteFileW(settings);if(!ok)return 27;
  puts("PASS: per-weapon grip opt-in persists, excludes other weapons and supports disabling; zero identity rejected.");
 }
 return 0;
}
