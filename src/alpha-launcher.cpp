#include <windows.h>
#include <shellapi.h>
#include <string>
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
 wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);
 if(!n||n>=32768)return 1;
 std::wstring root(path,n);root.resize(root.find_last_of(L"\\/"));
 wchar_t system[32768];if(!GetSystemDirectoryW(system,32768))return 2;
 std::wstring exe=std::wstring(system)+L"\\WindowsPowerShell\\v1.0\\powershell.exe";
 std::wstring script=root+L"\\Launch.ps1";
 if(GetFileAttributesW(script.c_str())==INVALID_FILE_ATTRIBUTES){MessageBoxW(nullptr,L"Extract the complete Fallout3VR ZIP first. Launch.ps1 is missing.",L"Fallout3VR",MB_ICONERROR);return 3;}
 int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);std::wstring option;
 if(argc==2&&std::wstring(argv[1])==L"--check")option=L" -CheckOnly";
 else if(argc==2&&std::wstring(argv[1])==L"--recover")option=L" -RecoverOnly";
 else if(argc==2&&std::wstring(argv[1])==L"--hd")option=L" -Profile HD";
 else if(argc==2&&std::wstring(argv[1])==L"--uhd")option=L" -Profile UHD";
 else if(argc>1){LocalFree(argv);return 4;}LocalFree(argv);
 std::wstring command=L"\""+exe+L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \""+script+L"\""+option;
 STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;PROCESS_INFORMATION pi{};
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&si,&pi)){
  MessageBoxW(nullptr,L"Cannot start Windows PowerShell. See README.md.",L"Fallout3VR",MB_ICONERROR);return 5;
 }
 CloseHandle(pi.hThread);WaitForSingleObject(pi.hProcess,INFINITE);DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);return static_cast<int>(code);
}
