#include <windows.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <vector>
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 1;
 FILE* f=nullptr;if(_wfopen_s(&f,argv[1],L"rb"))return 2;
 fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);if(n<=0||n>1048576){fclose(f);return 3;}
 std::vector<unsigned char> data(n);size_t read=fread(data.data(),1,n,f);fclose(f);if(read!=static_cast<size_t>(n))return 4;
 ID3DBlob* text=nullptr;HRESULT hr=D3DDisassemble(data.data(),data.size(),0,nullptr,&text);
 if(FAILED(hr)){printf("Error %08lx\n",hr);return 5;}
 fwrite(text->GetBufferPointer(),1,text->GetBufferSize(),stdout);text->Release();return 0;
}
