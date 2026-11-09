#include "input-release.h"
#include "trigger-fire.h"
#include "controller-move.h"
#include <cstdio>
#include <vector>
int main(){
 InputRelease guard;std::vector<unsigned> events;bool fail=false;
 auto emit=[&](unsigned k,bool down){if(fail)return false;events.push_back(k|(down?512u:0u));return true;};
 if(guard.send(256,true,100,emit))return 1; // Cannot press without render heartbeat.
 guard.begin(100,true);
 if(!guard.send(256,true,100,emit)||!guard.send(17,true,100,emit))return 2;
 if(guard.poll(350,true,emit))return 3; // Sustained valid press is allowed.
 if(guard.poll(351,true,emit)!=2||guard.send(256,true,352,emit))return 4;
 if(!guard.begin(360,true)||guard.begin(361,true))return 5;
 if(!guard.send(256,true,362,emit))return 6;
 guard.poll(400,true,emit); // Old mouse retry was cancelled; W release is retried.
 if(events.back()!=17)return 7;
 fail=true;if(guard.poll(410,false,emit))return 8; // Failed release remains owned.
 fail=false;if(guard.poll(430,false,emit)!=1||events.back()!=256)return 9;
 if(!guard.begin(440,true))return 10;
 // A foreground loss releases immediately even if rendering still works.
 if(!guard.send(17,true,441,emit)||guard.poll(442,false,emit)!=1)return 11;
 guard.begin(500,true);if(!guard.send(256,true,500,emit)||guard.poll(499,true,emit)!=1)return 12;
 if(guard.send(257,false,500,emit))return 13;
 // Production trigger/movement latches rearm only after neutral on recovery.
 guard.begin(1000,true);TriggerFire fire;ControllerMove move;
 auto mouse=[&](bool d){return guard.send(256,d,1000,emit);};
 auto key=[&](int i,bool d){return guard.send(17+i,d,1000,emit);};
 fire.update(true,0,mouse);fire.update(true,1,mouse);move.update(true,0,0,key);move.update(true,0,1,key);
 if(guard.poll(1300,true,emit)!=2||!guard.begin(1310,true))return 14;
 auto mouse2=[&](bool d){return guard.send(256,d,1310,emit);};
 auto key2=[&](int i,bool d){return guard.send(17+i,d,1310,emit);};
 fire.update(false,0,mouse2);move.update(false,0,0,key2);auto size=events.size();
 fire.update(true,1,mouse2);move.update(true,0,1,key2);if(events.size()!=size)return 15;
 fire.update(true,0,mouse2);move.update(true,0,0,key2);fire.update(true,1,mouse2);move.update(true,0,1,key2);
 if(events.size()!=size+2)return 16;
 puts("PASS: stalled renderer, focus loss, lost IPC, failed UP retry, backward clock, neutral rearm and old-UP cancellation; zero OS input emitted.");return 0;
}
