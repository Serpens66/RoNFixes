#include "fixes/multiplayer_search_failure/module.hpp"
#include <windows.h>
#include <cstring>
#include <stdexcept>
#include <iostream>
unsigned successes,errors,disconnects,throw_mode;char order[8];unsigned order_size;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
void __fastcall success(void*,void*,unsigned* vector){++successes;order[order_size++]='S';check(vector[0]==vector[1],"empty result");if(throw_mode==2)throw 42;}
void __fastcall error(void*,void*,unsigned* text){++errors;order[order_size++]='E';check(text[4]>0,"error text");if(throw_mode==1)throw 41;}
void __fastcall disconnected(void*,void*,unsigned*){++disconnects;order[order_size++]='D';}
int main(int argc,char** argv){try{
 check(argc==2,"DLL path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 const auto dll_path=std::filesystem::canonical(argv[1]);
 auto module=(unsigned char*)LoadLibraryExW(dll_path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);if(!module)throw std::runtime_error("DLL load: "+std::to_string(GetLastError()));
 const unsigned char original[]={0x8b,0xb5,0x50,0xff,0xff,0xff};check(!memcmp(module+0x15a23,original,6),"original failure exit");
 auto identity=rf::inspect_binary(argv[1]);check(rf::multiplayer_search_failure::supported(identity),"exact build");
 rf::HookManager manager(module,identity.image_size);
 auto requests=rf::multiplayer_search_failure::hooks_at(reinterpret_cast<std::uintptr_t>(module));manager.validate(requests);
 unsigned service[0x100]={},closure[24]={};
 void* success_table[]={nullptr,nullptr,reinterpret_cast<void*>(success)};void** success_object=success_table;
 void* error_table[]={nullptr,nullptr,reinterpret_cast<void*>(error)};void** error_object=error_table;
 void* disconnected_table[]={nullptr,nullptr,reinterpret_cast<void*>(disconnected)};void** disconnected_object=disconnected_table;
 service[0x1e4/4]=reinterpret_cast<unsigned>(&disconnected_object);
 closure[0]=reinterpret_cast<unsigned>(service);closure[0x2c/4]=reinterpret_cast<unsigned>(&success_object);closure[0x54/4]=reinterpret_cast<unsigned>(&error_object);
 unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){
  if(phase==1)manager.install("search_failure",requests);
  if(phase==2)manager.remove("search_failure");
  check(manager.count()==(phase==1?1u:0u),"hook count");
  for(unsigned proximity:{0u,4u})for(long status:{0L,long(0x80004005u),long(0x80072efdu)})for(throw_mode=0;throw_mode<3;++throw_mode){
   closure[1]=proximity;successes=errors=disconnects=order_size=0;int thrown=0;
   try{reinterpret_cast<void(__thiscall*)(void*,long)>(module+0x15840)(closure,status);}catch(int n){thrown=n;}
   bool failed=status<0;bool error_throw=failed&&throw_mode==1;bool reaches_success=!error_throw&&(!failed||phase!=1);
   check(errors==unsigned(failed)&&successes==unsigned(reaches_success),"terminal callback counts");
   check(disconnects==unsigned(status==long(0x80072efdu)),"disconnect notification");
   check(thrown==(error_throw?41:reaches_success&&throw_mode==2?42:0),"original exception semantics");
   if(failed&&reaches_success)check(order[order_size-2]=='E'&&order[order_size-1]=='S',"error then success order");
   ++cases;
  }
 }
 check(!memcmp(module+0x15a23,original,6),"original restored");
 std::cout<<"PASS "<<cases<<" original/failure-return/restored search callback cases; no SDK session or game\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
