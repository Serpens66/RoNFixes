#include "game/ee2024/build.hpp"
#include <windows.h>
#include <array>
#include <algorithm>
#include <cstdarg>
#include <iostream>
#include <stdexcept>
#include <string>
using Format=int(__cdecl*)(unsigned long long,wchar_t*,size_t,const wchar_t*,void*,va_list);
Format format;
unsigned long long options;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
int invoke(wchar_t* buffer,size_t capacity,const wchar_t* pattern,...){
 va_list args;va_start(args,pattern);int result=format(options|1,buffer,capacity,pattern,nullptr,args);va_end(args);return result;
}
int main(int argc,char** argv){try{
 check(argc==2,"path");auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.sha256=="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60"&&id.guid=="51c234a4-72ac-40a1-9c6e-752f236961d7"&&id.age==1&&id.machine==IMAGE_FILE_MACHINE_I386,"identity");
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto module=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(module,"load");
 format=*reinterpret_cast<Format*>(module+0x6f2c8);
 options=*reinterpret_cast<unsigned long long*(__cdecl*)()>(module+0x1630)();
 unsigned cases=0,witness=0;
 for(unsigned length:{0u,1u,510u,511u,512u,513u,1023u,1024u,2048u})for(bool prefix:{false,true}){
  std::wstring input(length,L'x');std::wstring expected=prefix?L"Data channel opened with "+input+L".":input;
  const wchar_t* pattern=prefix?L"Data channel opened with %ls.":L"%ls";
  // Witness uses enough actual storage even when the native advertised capacity is wrong.
  std::array<wchar_t,1025> original;original.fill(0x5555);std::fill_n(original.begin(),512,0);
  invoke(original.data(),1024,pattern,input.c_str());
  if(expected.size()>=512){check(original[512]!=0x5555,"original writes past real native buffer");++witness;}
  struct Guarded{wchar_t before;wchar_t text[512];wchar_t after;} bounded{};
  bounded.before=bounded.after=0x5555;
  int result=invoke(bounded.text,511,pattern,input.c_str());
  check(bounded.before==0x5555&&bounded.after==0x5555,"canaries preserved");
  check(bounded.text[511]==0,"reserved terminator preserved");
  const size_t kept=std::min<size_t>(511,expected.size());
  check(std::wstring(bounded.text)==expected.substr(0,kept),"bounded output preserves exact prefix");
  if(expected.size()<511)check(result==int(expected.size()),"short result");
  // Count512 alone leaves no terminator when all512 positions are filled.
  Guarded half{};half.before=half.after=0x5555;
  invoke(half.text,512,pattern,input.c_str());
  check(half.before==0x5555&&half.after==0x5555,"half-capacity canaries");
  if(expected.size()>=512)check(std::find(std::begin(half.text),std::end(half.text),0)==std::end(half.text),"count512 lacks terminator witness");
  std::cout<<"length="<<length<<" prefix="<<prefix<<" retained="<<kept<<" result="<<result<<'\n';++cases;
 }
 FreeLibrary((HMODULE)module);
 std::cout<<"PASS "<<cases<<" formatter boundaries; "<<witness<<" safe oversized-storage witnesses; no game/network\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
