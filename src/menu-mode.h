#pragma once
#include <cstdint>
#include <cstring>
// Observed engine UI states: gameplay=1, menu=2, transition/loading=3 or 5.
inline bool PanelInterfaceMode(unsigned mode){return mode==2||mode==3||mode==5;}
inline bool TerminalMenu(unsigned id){return id==1057||id==1055;}
inline unsigned MenuKeyAction(unsigned button,unsigned itemMenu){
 if(button==5&&itemMenu==1057)return 18u; // Computer menu: Escape; Activate was ignored in RC8 captures.
 if(button==5)return (itemMenu==1008||itemMenu==1014||TerminalMenu(itemMenu))?0u:2u;
 if(button==0&&itemMenu==1014)return 3u; // Lockpick torque: native Forward key, not Enter.
 return 9+button;
}
inline float PointerMenuTrigger(bool pipboy,float left,float right,bool confirm){
 return confirm?1.f:(pipboy&&left>right?left:right);
}
// Read-only menu stack from the local InterfaceManager layout. Reject unknown IDs.
inline unsigned IdentifyItemMenu(const unsigned* stack){
 bool inventory=false,container=false,lockpick=false;unsigned terminal=0;
 for(unsigned i=0;i<10;i++){
  unsigned id=stack[i];if(!id)continue;
  if(id<1000||id>=1060)return 0;
  if(id==1002)inventory=true;if(id==1008)container=true;if(id==1014)lockpick=true;if(TerminalMenu(id)){if(terminal&&terminal!=id)return 0;terminal=id;}
 }
 if(static_cast<unsigned>(inventory)+static_cast<unsigned>(container)+static_cast<unsigned>(lockpick)+(terminal?1u:0u)!=1)return 0;
 if(terminal)return terminal;
 if(lockpick)return 1014;
 return container?1008u:1002u;
}
inline bool CapturedPipboyInventory(const unsigned* stack,bool hasPipboy,unsigned mode){
 if(!hasPipboy||mode!=3||stack[0]!=1)return false;
 for(unsigned i=1;i<10;i++)if(stack[i])return false;
 return true;
}
inline bool MenuModeSignature(const unsigned char* code,uintptr_t base){
 const unsigned char tail[]={0x83,0x78,0x0c,0x01};uint32_t operand=0;
 if(!code||code[0]!=0xa1||memcmp(code+5,tail,4))return false;
 memcpy(&operand,code+1,4);return operand==base+0xe39ca4;
}
