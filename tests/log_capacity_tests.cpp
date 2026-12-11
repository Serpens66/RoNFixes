#include "fixes/multiplayer_log_capacity/module.hpp"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
void check(bool v,const char*s){if(!v)throw std::runtime_error(s);}
void* originalClose;
unsigned closes,notifications;bool throwing;
std::wstring expected;
using Log=void(__cdecl*)(void*,const wchar_t*,...);Log logFunction;void* logObject;bool nesting,inside;
void __fastcall close_observer(void* s,void*){
 ++closes;reinterpret_cast<void(__thiscall*)(void*)>(originalClose)(s);
 check(*reinterpret_cast<void**>(s)==nullptr,"native close cleared data");
}
void __fastcall sink(void*,void*,const unsigned char* s){
 ++notifications;auto size=*reinterpret_cast<const unsigned short*>(s+8);
 std::wstring value;
 if(size){auto guts=*reinterpret_cast<void*const*>(s);check(guts,"guts");auto text=*reinterpret_cast<wchar_t**>(guts);check(text[size]==0,"native text terminator");value.assign(text,size);}
 check(value==(inside?std::wstring(511,L'n'):expected),"native logged prefix");
 if(nesting&&!inside){
  inside=true;std::wstring nested(1024,L'n');
  try{logFunction(logObject,L"%ls",nested.c_str());}catch(...){inside=false;throw;}
  inside=false;
 }
 if(throwing)throw 73;
}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);check(rf::multiplayer_log_capacity::supported(id),"identity");
 auto base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 rf::HookManager hooks(base,id.image_size);auto requests=rf::multiplayer_log_capacity::hooks_at(reinterpret_cast<std::uintptr_t>(base));
 hooks.install("observe_close",std::vector<rf::HookRequest>{{"close",0x35a0,{0x55,0x8b,0xec,0x83,0xe4,0xf8},rf::HookKind::inline_hook,reinterpret_cast<void*>(close_observer),&originalClose}});
 auto log=reinterpret_cast<Log>(base+0x1bb30);logFunction=log;
 void* table[48]{};table[0xb4/4]=reinterpret_cast<void*>(sink);void** object=table;logObject=&object;
 unsigned cases=0;
 for(bool fixed:{false,true}){
  if(fixed)hooks.install("log_capacity",requests);
  for(unsigned length:{0u,1u,510u,511u,512u,513u,1023u,2048u})for(bool prefix:{false,true})for(bool fail:{false,true}){
   std::wstring input(length,L'x');auto complete=prefix?L"Data channel opened with "+input+L".":input;
   if(!fixed&&complete.size()>=512)continue; // Never execute native overflow or unterminated baseline.
   expected=complete.substr(0,fixed?511:complete.size());closes=notifications=0;throwing=fail;
   bool caught=false;try{log(&object,prefix?L"Data channel opened with %ls.":L"%ls",input.c_str());}catch(int n){check(n==73,"exception identity");caught=true;}
   check(caught==fail&&closes==1&&notifications==1,"one delivery and native cleanup on both exits");++cases;
  }
 }
 nesting=true;
 for(bool fail:{false,true}){
  expected=L"outer";closes=notifications=0;throwing=fail;bool caught=false;
  try{log(&object,L"%ls",L"outer");}catch(int n){check(n==73,"nested exception");caught=true;}
  check(caught==fail&&closes==2&&notifications==2&&!inside,"nested native cleanup");++cases;
 }
 hooks.remove("log_capacity");check(!memcmp(base+0x1bb74,requests[0].expected.data(),5),"restored count");hooks.remove("observe_close");check(!originalClose&&hooks.count()==0,"removed hooks");
 std::cout<<"PASS "<<cases<<" native log function cases, returning/throwing sink, original String cleanup; no game/network\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
