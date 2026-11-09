#include <windows.h>
#include <string>
bool StartRenderTrace(const wchar_t*);
extern "C" BOOL WINAPI Start(const wchar_t* folder) {
 HANDLE file=CreateFileW((std::wstring(folder)+L"Fallout3VR-bootstrap.log").c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE) return FALSE;
 SYSTEMTIME now;GetLocalTime(&now);
 char message[256];wsprintfA(message,"%04u-%02u-%02u %02u:%02u:%02u PID=%lu: Fallout3VR alpha module loaded automatically.\r\n",now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,GetCurrentProcessId());
 DWORD written=0;BOOL ok=WriteFile(file,message,lstrlenA(message),&written,nullptr);CloseHandle(file);
 return ok && StartRenderTrace(folder);
}
BOOL WINAPI DllMain(HMODULE,DWORD,LPVOID) {return TRUE;}
