#include <windows.h>
#include <iostream>
#include <string>
extern "C" DWORD WINAPI RoNFixesFixtureMarker() { return 0x46585231; }
extern "C" __declspec(naked) DWORD WINAPI RoNFixesFixtureTarget() { __asm { mov eax, 7 } __asm { ret } }
int wmain(int argc,wchar_t** argv) {
    if(argc!=4 || std::wstring(argv[1])!=L"space argument" || std::wstring(argv[2])!=L"quote\"argument" || std::wstring(argv[3])!=L"trailing\\") return 20;
    auto value=RoNFixesFixtureTarget();
    std::cout<<"Fixture: entry reached after bootstrap; hooked result="<<value<<"\n";
    return value==77 ? 0 : 21;
}
