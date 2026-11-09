#pragma once
#include <windows.h>
#include <array>
// Physical inputs owned by this bridge only. Call under one lock. The watchdog
// may release, but can never press or touch game/D3D objects. A new press cancels
// old release retries so a delayed UP cannot interrupt a later deliberate press.
class InputRelease {
 struct Key {bool held=false;unsigned retries=0;ULONGLONG retryAt=0;};
 std::array<Key,257> keys{};
 ULONGLONG heartbeat=0;bool enabled=false,tripped=false;
public:
 bool begin(ULONGLONG now,bool active){bool reset=tripped;heartbeat=now;enabled=active;tripped=false;return reset;}
 template<class Emit> bool send(unsigned key,bool down,ULONGLONG now,Emit emit){
  if(key>=keys.size()||(down&&(!enabled||tripped||now<heartbeat||now-heartbeat>250)))return false;
  if(!emit(key,down))return false;
  auto& k=keys[key];k.held=down;k.retries=down?0:2;k.retryAt=now+25;return true;
 }
 template<class Emit> unsigned poll(ULONGLONG now,bool available,Emit emit){
  unsigned released=0;bool expired=!available||!enabled||now<heartbeat||now-heartbeat>250;
  for(unsigned i=0;i<keys.size();i++){
   auto& k=keys[i];
   if(expired&&k.held){tripped=true;if(emit(i,false)){k.held=false;k.retries=2;k.retryAt=now+25;++released;}}
   else if(!k.held&&k.retries&&now>=k.retryAt){if(emit(i,false))--k.retries;k.retryAt=now+25;}
  }
  return released;
 }
};
