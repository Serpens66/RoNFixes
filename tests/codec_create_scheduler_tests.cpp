#include <windows.h>
#include "game/ee2024/build.hpp"
#include <iostream>
#include <stdexcept>
#include <cstring>
using byte=unsigned char;
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
unsigned mode,calls,destroyed;
void __fastcall invokeTask(void*,void*){++calls;switch(mode){case 1:throw std::bad_alloc();case 2:throw std::range_error("test");case 3:throw std::length_error("test");case 4:throw std::invalid_argument("test");case 5:throw 719;}}
void __fastcall destroyTask(void*,void*,bool){++destroyed;}
int main(int argc,char** argv){try{
 check(argc==2,"Proxy path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto i=rf::inspect_binary(path);
 check(i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1,"Proxy identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 auto update=reinterpret_cast<void(__thiscall*)(void*)>(b+0x12fc0);
 for(mode=0;mode<6;++mode){
  alignas(8) byte scheduler[16]{},task[56]{},cooldown[112]{},scheduled[8]{},function[4]{};
  void* functionTable[5]{};functionTable[2]=reinterpret_cast<void*>(&invokeTask);at<void*>(function,0)=functionTable;
  void* scheduledTable[5]{};scheduledTable[2]=b+0x23170;scheduledTable[4]=reinterpret_cast<void*>(&destroyTask);
  at<void*>(scheduled,0)=scheduledTable;at<void*>(scheduled,4)=cooldown;
  at<void*>(cooldown,0x2c)=function;at<unsigned long long>(cooldown,0x60)=0x12345678;at<unsigned>(cooldown,0x68)=77;
  at<void*>(task,0x24)=scheduled; // deadline0 is due; task storage is a single native-layout element.
  at<void*>(scheduler,0)=task;at<void*>(scheduler,4)=task+56;at<void*>(scheduler,8)=task+56;
  calls=destroyed=0;update(scheduler);
  check(calls==1&&destroyed==1,"invoke/destruction count");
  check(at<void*>(scheduler,4)==task,"scheduler removed task");
  check(at<unsigned>(cooldown,0x68)==0,"cooldown task ID cleared before invocation");
  check((at<unsigned long long>(cooldown,0x60)==0x12345678)==(mode!=0),"exception bypasses cooldown timestamp update");
  update(scheduler);check(calls==1&&destroyed==1,"no implicit retry");
 }
 std::cout<<"PASS 6 original Scheduler/Cooldown cases: normal, bad_alloc, range_error, length_error, invalid_argument, integer; task removed, exceptions swallowed, ID cleared, no retry. No game/network.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
