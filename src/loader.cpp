#include <windows.h>
#include <string>
static HMODULE self;
static INIT_ONCE once=INIT_ONCE_STATIC_INIT;
static HMODULE realInput;
static std::wstring base;
static void log(const char* message) {
 HANDLE f=CreateFileW((base+L"Fallout3VR-loader.log").c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(f!=INVALID_HANDLE_VALUE) {DWORD written;WriteFile(f,message,static_cast<DWORD>(strlen(message)),&written,nullptr);CloseHandle(f);}
}
static BOOL CALLBACK initialize(PINIT_ONCE, PVOID, PVOID*) {
 wchar_t path[32768];DWORD n=GetModuleFileNameW(self,path,32768);
 if(!n || n>=32768) return FALSE;
 base=std::wstring(path,n);base.resize(base.find_last_of(L"\\/")+1);
 wchar_t system[32768];UINT length=GetSystemDirectoryW(system,32768);
 if(!length || length>=32768) return FALSE;
 realInput=LoadLibraryExW((std::wstring(system)+L"\\dinput8.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!realInput) {log("ERROR: system dinput8 unavailable\r\n");return FALSE;}
 log("Fallout3VR bootstrap 0.1 x86 initialized; forwarding system DirectInput.\r\n");
 wchar_t d3dPath[32768];HMODULE d3d=GetModuleHandleW(L"d3d9.dll");
 if(d3d && GetModuleFileNameW(d3d,d3dPath,32768)) {
  char utf8[65536];int bytes=WideCharToMultiByte(CP_UTF8,0,d3dPath,-1,utf8,65536,nullptr,nullptr);
  if(bytes) {log("D3D9 loaded: ");log(utf8);log("\r\n");}
 }
 // Initialize a specifically named module outside DllMain, after DirectInput's first call.
 HMODULE module=LoadLibraryExW((base+L"Fallout3VR-Bootstrap.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(module) {
  auto start=reinterpret_cast<BOOL(WINAPI*)(const wchar_t*)>(GetProcAddress(module,"Fallout3VR_Start"));
  if(start && start(base.c_str())) log("Bootstrap module started; see bootstrap and render logs for stage/status.\r\n");
  else log("ERROR: bootstrap entry point failed.\r\n");
 } else log("ERROR: bootstrap module missing or failed to load; game input remains available.\r\n");
 return TRUE;
}
static FARPROC resolve(const char* name) {
 if(!InitOnceExecuteOnce(&once,initialize,nullptr,nullptr)) return nullptr;
 return GetProcAddress(realInput,name);
}
extern "C" HRESULT WINAPI ProxyCreate(HINSTANCE h,DWORD version,REFIID iid,LPVOID* output,LPUNKNOWN outer) {
 auto fn=reinterpret_cast<HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN)>(resolve("DirectInput8Create"));
 return fn?fn(h,version,iid,output,outer):E_FAIL;
}
extern "C" HRESULT WINAPI ProxyCanUnload() {auto fn=reinterpret_cast<HRESULT(WINAPI*)()>(resolve("DllCanUnloadNow"));return fn?fn():S_FALSE;}
extern "C" HRESULT WINAPI ProxyGetClass(REFCLSID c,REFIID i,LPVOID* p) {auto fn=reinterpret_cast<HRESULT(WINAPI*)(REFCLSID,REFIID,LPVOID*)>(resolve("DllGetClassObject"));return fn?fn(c,i,p):E_FAIL;}
extern "C" HRESULT WINAPI ProxyRegister() {auto fn=reinterpret_cast<HRESULT(WINAPI*)()>(resolve("DllRegisterServer"));return fn?fn():E_FAIL;}
extern "C" HRESULT WINAPI ProxyUnregister() {auto fn=reinterpret_cast<HRESULT(WINAPI*)()>(resolve("DllUnregisterServer"));return fn?fn():E_FAIL;}
BOOL WINAPI DllMain(HMODULE module,DWORD reason,LPVOID) {
 if(reason==DLL_PROCESS_ATTACH) {self=module;DisableThreadLibraryCalls(module);}return TRUE;
}
