#pragma once
#include <windows.h>
#include <cwchar>
struct ScanBinding {WORD scan=0;bool extended=false;};
inline ScanBinding DecodeScan(unsigned code){
 if(code>0&&code<0x80)return {static_cast<WORD>(code),false};
 switch(code){
 case 0x9c:case 0x9d:case 0xb5:case 0xb8:case 0xc7:case 0xc8:case 0xc9:
 case 0xcb:case 0xcd:case 0xcf:case 0xd0:case 0xd1:case 0xd2:case 0xd3:
 case 0xdb:case 0xdc:case 0xdd:return {static_cast<WORD>(code&0x7f),true};
 default:return {};
 }
}
inline ScanBinding ParseControlBinding(const wchar_t* value){
 if(!value||wcslen(value)!=8)return {};
 unsigned packed=0;
 for(int i=0;i<8;i++){
  wchar_t c=value[i];unsigned digit;
  if(c>=L'0'&&c<=L'9')digit=c-L'0';
  else if(c>=L'a'&&c<=L'f')digit=c-L'a'+10;
  else if(c>=L'A'&&c<=L'F')digit=c-L'A'+10;
  else return {};
  packed=(packed<<4)|digit;
 }
 return DecodeScan(packed>>16);
}
class ControllerKeys {
 bool held[21]{};
public:
 ScanBinding bindings[21]={{0x12,false},{0x13,false},{0x0f,false},{0x11,false},{0x1f,false},{0x1e,false},{0x20,false},{0x39,false},{0x1d,false},
  {0x1c,false},{0x48,true},{0x50,true},{0x4b,true},{0x4d,true},{0x2a,false},{0x3b,false},{0x3c,false},{0x3d,false},{0x01,false},{0x49,true},{0x51,true}}; // Menu: Enter, arrows.
 // Call only before input starts. Missing entries retain defaults; explicit invalid/unbound entries disable the action.
 void load(const wchar_t* path){
  static const wchar_t* names[9]={L"Activate",L"Ready Item",L"Menu Mode",L"Forward",L"Back",L"Slide Left",L"Slide Right",L"Jump",L"Crouch/Sneak"};
  for(unsigned i=0;i<9;i++){
   wchar_t value[64]{};GetPrivateProfileStringW(L"Controls",names[i],L"__missing__",value,64,path);
   if(wcscmp(value,L"__missing__")!=0)bindings[i]=ParseControlBinding(value);
  }
 }
 template<class Send> bool send(unsigned action,bool down,Send emit){
  if(action>=21)return false;
  if(held[action]==down)return true;
  auto key=bindings[action];if(!key.scan)return !down;
  bool shared=false;
  for(unsigned i=0;i<21;i++)if(i!=action&&held[i]&&bindings[i].scan==key.scan&&bindings[i].extended==key.extended)shared=true;
  // Keep a shared physical key down until the last controller action releases it.
  if(!shared&&!emit(key,down))return false;
  held[action]=down;return true;
 }
};
