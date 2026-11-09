#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <cstdio>
int wmain(int argc,wchar_t** argv) {
 if(argc!=2)return 1;
 HMODULE proxy=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!proxy){printf("Load failed %lu\n",GetLastError());return 2;}
 auto create=reinterpret_cast<HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN)>(GetProcAddress(proxy,"DirectInput8Create"));
 if(!create)return 3;
 IDirectInput8W* input=nullptr;
 HRESULT hr=create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,reinterpret_cast<void**>(&input),nullptr);
 printf("DirectInput8Create: 0x%08lx\n",hr);
 if(FAILED(hr)||!input)return 4;
 IDirectInputDevice8W* keyboard=nullptr;
 hr=input->CreateDevice(GUID_SysKeyboard,&keyboard,nullptr);
 printf("Keyboard CreateDevice: 0x%08lx\n",hr);
 if(keyboard)keyboard->Release();input->Release();
 return FAILED(hr)?5:0;
}
