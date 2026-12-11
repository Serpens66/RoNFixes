#include "fixes/multiplayer_pump_counter/module.hpp"
#include <windows.h>
#include <vector>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "pump_counter_fixture.hpp"
extern "C" {void __cdecl __CxxFrameHandler3();std::uintptr_t rf_create_test_original_handler;void rf_create_test_handler();}
unsigned char* image;unsigned mode,ticks,depth;std::int32_t* counter;
void check(bool value){if(!value)throw std::runtime_error("pump counter assertion");}
using Pump=void(__thiscall*)(void*);
void __cdecl timeout(){if(mode==1)throw 101;}
int __fastcall process(void*,void*,unsigned){return 0;}
void __fastcall online_process(void*,void*){}
void __fastcall early_exit(void*,void*){throw 106;}
void __fastcall tick(void*,void*) {
 ++ticks;
 if(mode==2)throw 102;
 if(mode==3 && depth)throw 103;
 if(mode==4 && depth)throw 104;
 if(mode>=3 && mode<=5 && depth<2) {
  ++depth;
  try {reinterpret_cast<Pump>(image+0x551300)(image);}
  catch(int value){--depth;if(mode==4 && value==104)return;throw;}
  --depth;
 }
}
void* service_table[64]{};void** service=service_table;
void* __cdecl get_service(){return &service;}
template<class T>T& at(unsigned r){return *reinterpret_cast<T*>(image+r);}
LONG CALLBACK diagnose(EXCEPTION_POINTERS* e) {
 if(e->ExceptionRecord->ExceptionCode==EXCEPTION_ACCESS_VIOLATION) {
  auto* c=e->ContextRecord;
  std::cerr<<"AV eip="<<std::hex<<c->Eip<<" relative="<<(c->Eip-reinterpret_cast<std::uintptr_t>(image))
   <<" address="<<e->ExceptionRecord->ExceptionInformation[1]<<" eax="<<c->Eax<<" ecx="<<c->Ecx<<" edx="<<c->Edx<<" esp="<<c->Esp<<"\n";
 }
 return EXCEPTION_CONTINUE_SEARCH;
}
int main() try {
 std::cout<<"phase main\n"<<std::flush;
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);AddVectoredExceptionHandler(1,diagnose);
 image=static_cast<unsigned char*>(VirtualAlloc(nullptr,0xb00000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));check(image!=nullptr);
 for(const auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocations)at<unsigned>(r)+=unsigned(reinterpret_cast<std::uintptr_t>(image)-0x400000);
 auto jump=[&](unsigned r,void* target){image[r]=0xe9;at<unsigned>(r+1)=unsigned(reinterpret_cast<std::uintptr_t>(target)-reinterpret_cast<std::uintptr_t>(image+r+5));};
 jump(0x559e40,reinterpret_cast<void*>(timeout));jump(0x550f30,reinterpret_cast<void*>(process));jump(0x15e0c4,reinterpret_cast<void*>(__CxxFrameHandler3));
 rf_create_test_original_handler=reinterpret_cast<std::uintptr_t>(image+0x6a6157);at<void*>(0x551306)=reinterpret_cast<void*>(rf_create_test_handler);
 at<void*>(0x6c503c)=reinterpret_cast<void*>(get_service);service_table[0xe4/4]=reinterpret_cast<void*>(tick);
 at<void*>(0x8c4b40)=image+0xaf0000;at<void*>(0xaf0000)=image+0xaf0004;
 counter=&at<std::int32_t>(0xae12e0);
 FlushInstructionCache(GetCurrentProcess(),image,0xb00000);
 std::cout<<"phase fixture ready\n"<<std::flush;
 auto call=[&]{int caught=0;try{reinterpret_cast<Pump>(image+0x551300)(image);}catch(int value){caught=value;}return caught;};
 std::cout<<"phase baseline call\n"<<std::flush;
 mode=2;*counter=0;ticks=depth=0;
 check(call()==102 && *counter==1);check(call()==102 && *counter==2);
 mode=0;check(call()==0 && ticks==2 && *counter==2);
 std::cout<<"PASS vanilla reproduction: two escaping Tick exceptions leave depth2; subsequent normal call skips Tick.\n";
 rf::HookManager hooks(image,0xb00000);hooks.install("pump_counter",rf::multiplayer_pump_counter::hooks_at(reinterpret_cast<std::uintptr_t>(image)));
 void* online_table[4]{nullptr,nullptr,nullptr,reinterpret_cast<void*>(online_process)};
 unsigned char online[0x40]{};auto* online_vtable=online_table;memcpy(online,&online_vtable,4);online[0x34]=1;
 void* manager_table[50]{};manager_table[0xc4/4]=reinterpret_cast<void*>(early_exit);void** manager=manager_table;
 unsigned cases=0;
 for(int initial:{0,1,2})for(mode=0;mode<7;++mode) {
  *counter=initial;ticks=depth=0;
  at<void*>(0xaf0004)=mode==6?online:nullptr;at<unsigned>(0xa335c8)=1;at<unsigned char>(0xabb5f0)=1;at<void*>(0x806210)=&manager;
  const int caught=call();
  const int expected=initial==2?0:mode==1?101:mode==2?102:mode==3 && initial==0?103:mode==6?106:0;
  check(caught==expected && *counter==initial && depth==0);
  if(initial==2 || mode==1 || mode==6)check(ticks==0);
  else check(ticks==unsigned(initial==0 && mode>=3 && mode<=5?2:1));
  ++cases;
 }
 at<void*>(0xaf0004)=nullptr;*counter=0;ticks=depth=0;mode=2;
 check(call()==102 && *counter==0);check(call()==102 && *counter==0);mode=0;check(call()==0 && ticks==3 && *counter==0);++cases;
 hooks.remove("pump_counter");VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" patched original-body cases: entry depths0/1/2, timeout/Tick/early-exit exceptions, nested propagate/catch/normal and processing after two failures. SafeSEH delegate and original EH data retained; callees controlled.\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<" mode="<<mode<<" depth="<<(counter?*counter:-99)<<" ticks="<<ticks<<"\n";return 1;}
