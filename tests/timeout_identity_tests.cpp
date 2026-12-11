#include <windows.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
#include <string>
#include <new>
#include <thread>
#include <atomic>
#include "fixes/multiplayer_timeout_identity/module.hpp"
#include "fixes/multiplayer_tick_wrap/module.hpp"
#include "hooks/manager.hpp"
#include "timeout_fixture.hpp"
using byte=unsigned char;
extern "C" void __cdecl __CxxFrameHandler3();
extern "C" {std::uintptr_t rf_timeout_original_handler;void rf_timeout_handler();}
std::atomic<long> live_new_allocations=0;
thread_local unsigned fail_new_after=0xffffffffu;
void* operator new(size_t size){
 if(fail_new_after!=0xffffffffu){if(fail_new_after--==0){fail_new_after=0xffffffffu;throw std::bad_alloc();}}
 if(auto p=std::malloc(size?size:1)){++live_new_allocations;return p;}throw std::bad_alloc();
}
void operator delete(void* p) noexcept {if(p)--live_new_allocations;std::free(p);}
void operator delete(void* p,size_t) noexcept {::operator delete(p);}
byte* image;
thread_local byte players[8][0xac];
thread_local std::wstring ids[8];
thread_local void* active_sys;
unsigned service_table[8]{},messenger_table[9]{};
void* service=service_table;void* messenger=messenger_table;
constexpr unsigned now=100000;
thread_local unsigned clock_value=now;
thread_local unsigned allocations=0,pulses=0,active_case=0,mutation=0;
thread_local unsigned bad_notifications=0,bad_removals=0,remaining=0;
thread_local bool mutated=false,external_removal=false;
thread_local bool notified[8]{},replaced[8]{};
constexpr unsigned overlap_rounds=32;
HANDLE overlap_events[overlap_rounds][2]{};
thread_local unsigned overlap_lane=0,overlap_round=0;
thread_local unsigned exception_after=0,nested_caught=0;
template<class T> T& field(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool ok,unsigned line){if(!ok){std::cerr<<"FAIL line="<<line<<" case="<<active_case<<std::endl;ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
LONG WINAPI report_exception(EXCEPTION_POINTERS* p){std::cerr<<"EXCEPTION code="<<std::hex<<p->ExceptionRecord->ExceptionCode<<" address="<<p->ExceptionRecord->ExceptionAddress<<" image="<<static_cast<void*>(image)<<std::dec<<" case="<<active_case<<std::endl;return EXCEPTION_EXECUTE_HANDLER;}
void jump(unsigned rva,void* target){image[rva]=0xe9;field<unsigned>(image,rva+1)=static_cast<unsigned>(reinterpret_cast<uintptr_t>(target)-reinterpret_cast<uintptr_t>(image+rva+5));}
unsigned slot(void* p){for(unsigned i=0;i<8;++i)if(p==players[i])return i;require(false);return 0;}
bool live(void* p){for(unsigned i=0;i<field<unsigned>(active_sys,4);++i)if(field<void*>(active_sys,8+4*i)==p)return true;return false;}
void borrow_id(unsigned i){auto p=players[i]+0x2c;memset(p,0,24);unsigned n=static_cast<unsigned>(ids[i].size());field<unsigned>(p,16)=n;field<unsigned>(p,20)=n<8?7:n;if(n<8)memcpy(p,ids[i].c_str(),(n+1)*2);else field<const wchar_t*>(p,0)=ids[i].c_str();}
void destroy(void* p){reinterpret_cast<void(__thiscall*)(void*,void*,int)>(image+0x18a90)(active_sys,p,0);}
void construct(void* p){reinterpret_cast<void*(__thiscall*)(void*)>(image+0x273a0)(p);}
void run_pulse(){reinterpret_cast<void(__thiscall*)(void*)>(image+0x1a2e0)(active_sys);}
void __fastcall close_string(void*,void*){}
void* __fastcall string_one(void* s,void*,const void*){return s;}
int __fastcall reinit(void*,void*,int,int){return 1;}
const char* __fastcall as_char(void*,void*){return "";}
void* __fastcall get_name(void*,void*,void* out){return out;}
void __fastcall log_line(void*,void*,void*){}
void __cdecl log_format(void*,const wchar_t*,...){}
unsigned long long __stdcall clock_now(){return clock_value;}
int __fastcall status(void*,void*){return 2;}
void __fastcall pulse(void*,void*){++pulses;}
void* __cdecl copy_adapter(void* a,const void* b,size_t n){return std::memmove(a,b,n);}
int __cdecl number(unsigned,wchar_t* dst,size_t,int){dst[0]=L'0';dst[1]=0;return 0;}
void __fastcall grow(void* a,void*,int){require(field<unsigned>(a,0x10)==0);field<unsigned>(a,8)=8;field<void*>(a,0x10)=std::calloc(8,4);require(field<void*>(a,0x10));++allocations;}
void __cdecl free_array(void* a){if(a){require(allocations>0);--allocations;std::free(a);}}
// Stable synthetic codec isolates the timeout bug from the separate wire-index defect.
void __fastcall serialize(void*,void*,void* id,unsigned* out){for(unsigned i=0;i<8;++i)if(id==players[i]+0x2c){*out=i;return;}require(false);}
void __fastcall destroy_message(void*,void*,byte* request,int erase){unsigned id;memcpy(&id,request+1,4);require(id<8&&!erase);destroy(players[id]);}
void __fastcall on_timeout(void*,void*,void* p){
 unsigned i=slot(p);
 if(!live(p)||field<unsigned>(p,0xa0)==now||replaced[i]||notified[i])++bad_notifications;
 notified[i]=true;
 if(mutation==8){
  // This injected exception occurs before the synthetic callback commits.
  // Retrying this target after unwind is valid; completed callbacks remain tracked.
  if(exception_after--==0){notified[i]=false;throw 42;}return;
 }
 if(mutated||mutation<3)return;mutated=true;
 if(mutation==9){
  mutation=8;exception_after=0;
  try{run_pulse();require(false);}catch(int value){require(value==42);++nested_caught;}
  mutation=0;return;
 }
 if(mutation==7){
  require(SetEvent(overlap_events[overlap_round][overlap_lane]));
  require(WaitForSingleObject(overlap_events[overlap_round][1-overlap_lane],5000)==WAIT_OBJECT_0);
  return;
 }
 if(mutation==3){reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0x1a020)(active_sys,p);return;}
 if(mutation==5){run_pulse();return;}
 external_removal=true;destroy(p);external_removal=false;
 // Retain storage but construct a distinct native incarnation at the same address.
 construct(p);if(mutation==6)ids[i][0]=L'Z';borrow_id(i);replaced[i]=true;
 field<unsigned>(p,0xa0)=1; // Same timestamp deliberately exercises constructor invalidation.
 auto& count=field<unsigned>(active_sys,4);require(count<8);field<void*>(active_sys,8+4*count++)=p;
}
void __fastcall on_deleted(void*,void*,void* p){
 unsigned i=slot(p);
 if(!external_removal&&(field<unsigned>(p,0xa0)==now||replaced[i]))++bad_removals;
 if(mutated||mutation==0||mutation>2)return;mutated=true;external_removal=true;
 if(mutation==1){while(field<unsigned>(active_sys,4))destroy(field<void*>(active_sys,8));}
 else if(field<unsigned>(active_sys,4))destroy(field<void*>(active_sys,8));
 external_removal=false;
}
void install(){
 image=static_cast<byte*>(VirtualAlloc(nullptr,0x140000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)field<unsigned>(image,r)+=static_cast<unsigned>(reinterpret_cast<uintptr_t>(image)-0x10000000);
 // Windows validates the handler entry against the test EXE's SafeSEH table.
 // Continue through the unchanged native handler and native unwind metadata.
 rf_timeout_original_handler=reinterpret_cast<uintptr_t>(image+0x66968);
 field<void*>(image,0x1a2e6)=reinterpret_cast<void*>(rf_timeout_handler);
 jump(0x64080,reinterpret_cast<void*>(__CxxFrameHandler3));
 for(auto r:{0x8840u,0x88b0u,0x9700u,0x33a0u,0x9480u,0x9670u})jump(r,reinterpret_cast<void*>(string_one));
 jump(0x35a0,reinterpret_cast<void*>(close_string));jump(0xb390,reinterpret_cast<void*>(reinit));jump(0x13ad0,reinterpret_cast<void*>(as_char));jump(0x13d80,reinterpret_cast<void*>(get_name));
 jump(0x20540,reinterpret_cast<void*>(grow));jump(0x175b0,reinterpret_cast<void*>(serialize));jump(0x18950,reinterpret_cast<void*>(destroy_message));jump(0x6408c,reinterpret_cast<void*>(copy_adapter));jump(0x17db0,reinterpret_cast<void*>(pulse));
 field<void*>(image,0x6f050)=reinterpret_cast<void*>(clock_now);field<void*>(image,0x6f1cc)=reinterpret_cast<void*>(number);field<void*>(image,0x6f210)=reinterpret_cast<void*>(free_array);
 field<void*>(image,0x7637c+0xb4)=reinterpret_cast<void*>(log_line);field<void*>(image,0x7637c+0xbc)=reinterpret_cast<void*>(log_format);
 service_table[7]=reinterpret_cast<unsigned>(status);messenger_table[7]=reinterpret_cast<unsigned>(on_deleted);messenger_table[8]=reinterpret_cast<unsigned>(on_timeout);
}

void check_wrap_cases(rf::HookManager& manager) {
    auto hooks = rf::multiplayer_tick_wrap::hooks_at(reinterpret_cast<std::uintptr_t>(image));
    bool failed = false;
    try { manager.install_test_failure("tick_wrap", hooks, 1); }
    catch (const std::exception&) { failed = true; }
    require(failed);
    for (const auto& hook : hooks)
        require(memcmp(image + hook.rva, hook.expected.data(), hook.expected.size()) == 0);
    manager.install("tick_wrap", hooks);
    struct Case {
        unsigned tick, last_send, last_receive;
        bool sends, drops;
    };
    constexpr Case cases[]{
        {100000, 96000, 80000, false, false},
        {100000, 95999, 79999, true, true},
        {0xffffffffu - 999, 0xffffffffu - 1999, 0xffffffffu - 2999, false, false},
        {100, 0xffffffffu - 5000, 0xffffffffu - 5000, true, false},
        {16000, 16000, 0xffffffffu - 5000, false, true},
        {0xffffffffu - 2000, 0xffffffffu - 2000, 10000, false, false},
        {68000, 68000, 70000, false, false},
        {90000, 90000, 70000, false, false},
        {90001, 90001, 70000, false, true},
    };
    for (const auto& test : cases) {
        byte sys[0x400]{};
        active_sys = sys;
        clock_value = test.tick;
        pulses = bad_notifications = bad_removals = mutation = 0;
        memset(notified, 0, sizeof notified);
        memset(replaced, 0, sizeof replaced);
        field<void*>(sys, 0) = image + 0x7637c;
        field<unsigned>(sys, 4) = 2;
        field<void*>(sys, 0x28) = players[0];
        field<unsigned>(sys, 0x58) = 0x40;
        field<void*>(sys, 0x5c) = &messenger;
        field<void*>(sys, 0xcc) = &service;
        field<unsigned>(sys, 0x26c) = 20000;
        field<unsigned>(sys, 0x2dc) = test.last_send;
        for (unsigned i = 0; i < 2; ++i) {
            construct(players[i]);
            ids[i].assign(1, static_cast<wchar_t>(L'a' + i));
            borrow_id(i);
            field<void*>(sys, 8 + 4*i) = players[i];
            field<unsigned>(players[i], 0x20) = i == 0 ? 4 : 0;
            field<unsigned>(players[i], 0xa0) = i == 0 ? test.tick : test.last_receive;
        }
        run_pulse();
        require(pulses == (test.sends ? 1u : 0u) && notified[1] == test.drops && !notified[0]);
        require(field<unsigned>(sys, 4) == (test.drops ? 1u : 2u));
        require(field<unsigned>(sys, 0x2dc) == (test.sends ? test.tick : test.last_send));
        require(!allocations && !bad_notifications && !bad_removals);
    }
    clock_value = now;
    manager.remove("tick_wrap");
    for (const auto& hook : hooks)
        require(memcmp(image + hook.rva, hook.expected.data(), hook.expected.size()) == 0);
    std::cout << "PASS tick wrap: nine native cases with timeout identity installed\n";
}

int main(){try{
 rf::BuildIdentity identity{};identity.machine=IMAGE_FILE_MACHINE_I386;identity.sha256="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60";identity.guid="51c234a4-72ac-40a1-9c6e-752f236961d7";identity.age=1;
 require(rf::multiplayer_timeout_identity::supported(identity));
 auto wrong=identity;wrong.age=2;require(!rf::multiplayer_timeout_identity::supported(wrong));
 wrong=identity;wrong.guid[0]='0';require(!rf::multiplayer_timeout_identity::supported(wrong));
 wrong=identity;wrong.sha256[0]='0';require(!rf::multiplayer_timeout_identity::supported(wrong));
 wrong=identity;wrong.machine=IMAGE_FILE_MACHINE_AMD64;require(!rf::multiplayer_timeout_identity::supported(wrong));
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);SetUnhandledExceptionFilter(report_exception);install();
 rf::HookManager manager(image,0x140000);auto requests=rf::multiplayer_timeout_identity::hooks_at(reinterpret_cast<uintptr_t>(image));
 const std::vector<byte> local_drop(image+0x1af8b,image+0x1af98);
 unsigned original_bad=0;
 for(unsigned patched=0;patched<2;++patched){
  if(patched)manager.install("timeout_identity",requests);
  for(unsigned length:{1u,8u,2048u})for(mutation=0;mutation<7;++mutation){
   bad_notifications=bad_removals=remaining=0;
   for(unsigned count=0;count<=8;++count)for(unsigned mask=0;mask<(1u<<count);++mask){
    byte sys[0x400]{};active_sys=sys;field<void*>(sys,0)=image+0x7637c;field<unsigned>(sys,4)=count;field<void*>(sys,0x28)=players[0];field<unsigned>(sys,0x58)=0x40;field<void*>(sys,0x5c)=&messenger;field<void*>(sys,0xcc)=&service;field<unsigned>(sys,0x26c)=10000;field<unsigned>(sys,0x2dc)=now;
    memset(players,0,sizeof players);memset(notified,0,sizeof notified);memset(replaced,0,sizeof replaced);mutated=false;external_removal=false;
    for(unsigned i=0;i<count;++i){construct(players[i]);ids[i].assign(length,static_cast<wchar_t>(L'a'+i));borrow_id(i);field<void*>(sys,8+4*i)=players[i];field<unsigned>(players[i],0x20)=i==0?4:0;field<unsigned>(players[i],0xa0)=mask&(1u<<i)?1:now;}
    run_pulse();require(allocations==0);
    for(unsigned j=0;j<field<unsigned>(sys,4);++j){auto p=field<void*>(sys,8+4*j);if(field<unsigned>(p,0xa0)!=now&&!replaced[slot(p)])++remaining;}
    ++active_case;
   }
   std::cout<<"mode="<<patched<<" length="<<length<<" mutation="<<mutation<<" wrong_notify="<<bad_notifications<<" wrong_remove="<<bad_removals<<" expired_remaining="<<remaining<<std::endl;
   if(patched)require(!bad_notifications&&!bad_removals&&!remaining);else original_bad+=bad_notifications+bad_removals+remaining;
  }
 }
 require(original_bad>0&&active_case==21462&&pulses==0);
 unsigned allocation_cases=0;
 for(unsigned failure=0;failure<8;++failure){
  byte sys[0x400]{};active_sys=sys;field<void*>(sys,0)=image+0x7637c;field<unsigned>(sys,4)=8;field<void*>(sys,0x28)=players[0];field<unsigned>(sys,0x58)=0x40;field<void*>(sys,0x5c)=&messenger;field<void*>(sys,0xcc)=&service;field<unsigned>(sys,0x26c)=10000;field<unsigned>(sys,0x2dc)=now;
  memset(players,0,sizeof players);memset(notified,0,sizeof notified);memset(replaced,0,sizeof replaced);mutation=0;mutated=false;bad_notifications=bad_removals=0;
  for(unsigned i=0;i<8;++i){construct(players[i]);ids[i].assign(2048,static_cast<wchar_t>(L'a'+i));borrow_id(i);field<void*>(sys,8+4*i)=players[i];field<unsigned>(players[i],0x20)=i==0?4:0;field<unsigned>(players[i],0xa0)=1;}
  // Only snapshot strings allocate via new between arming and the caught failure.
  // Native Array allocation deliberately uses calloc in this fixture.
  fail_new_after=failure;run_pulse();require(fail_new_after==0xffffffffu&&allocations==0&&field<unsigned>(sys,4)==8);
  for(bool value:notified)require(!value);
  run_pulse();require(allocations==0&&field<unsigned>(sys,4)==0&&!bad_notifications&&!bad_removals);
 ++allocation_cases;
 }
 unsigned exception_cases=0;
 for(unsigned length:{1u,2048u})for(unsigned failure=0;failure<7;++failure)for(unsigned nesting=0;nesting<2;++nesting){
  byte sys[0x400]{};active_sys=sys;field<void*>(sys,0)=image+0x7637c;field<unsigned>(sys,4)=8;field<void*>(sys,0x28)=players[0];field<unsigned>(sys,0x58)=0x40;field<void*>(sys,0x5c)=&messenger;field<void*>(sys,0xcc)=&service;field<unsigned>(sys,0x26c)=10000;field<unsigned>(sys,0x2dc)=now;
  memset(players,0,sizeof players);memset(notified,0,sizeof notified);memset(replaced,0,sizeof replaced);mutation=nesting?9:8;mutated=false;bad_notifications=bad_removals=0;exception_after=failure;nested_caught=0;
  for(unsigned i=0;i<8;++i){construct(players[i]);ids[i].assign(length,static_cast<wchar_t>(L'a'+i));borrow_id(i);field<void*>(sys,8+4*i)=players[i];field<unsigned>(players[i],0x20)=i==0?4:0;field<unsigned>(players[i],0xa0)=1;}
  // Keep the local player live: native removal clears Sys::local_player,
  // after which check_pulse intentionally does nothing on subsequent calls.
  field<unsigned>(players[0],0xa0)=now;
  long before=live_new_allocations.load();bool caught=false;
  try{run_pulse();}catch(int value){require(value==42);caught=true;}
  require(caught==!nesting&&allocations==0&&live_new_allocations.load()==before);
  if(nesting){require(nested_caught==1&&field<unsigned>(sys,4)==1);}
  else {require(field<unsigned>(sys,4)==8-failure);memset(notified,0,sizeof notified);mutation=0;run_pulse();require(field<unsigned>(sys,4)==1);}
  if(bad_notifications||bad_removals||allocations||live_new_allocations.load()!=before)
   std::cerr<<"unwind length="<<length<<" throw_after="<<failure<<" nested="<<nesting<<" wrong_notify="<<bad_notifications<<" wrong_remove="<<bad_removals<<" native_arrays="<<allocations<<" heap_delta="<<live_new_allocations.load()-before<<std::endl;
  require(!bad_notifications&&!bad_removals&&allocations==0&&live_new_allocations.load()==before);++exception_cases;
 }
 unsigned overlap_completed[2]{};
 for(auto& round:overlap_events)for(auto& event:round){event=CreateEventW(nullptr,TRUE,FALSE,nullptr);require(event);}
 auto overlap_worker=[&](unsigned lane){
  overlap_lane=lane;
  for(overlap_round=0;overlap_round<overlap_rounds;++overlap_round){
   byte sys[0x400]{};active_sys=sys;field<void*>(sys,0)=image+0x7637c;field<unsigned>(sys,4)=8;field<void*>(sys,0x28)=players[0];field<unsigned>(sys,0x58)=0x40;field<void*>(sys,0x5c)=&messenger;field<void*>(sys,0xcc)=&service;field<unsigned>(sys,0x26c)=10000;field<unsigned>(sys,0x2dc)=now;
   memset(players,0,sizeof players);memset(notified,0,sizeof notified);memset(replaced,0,sizeof replaced);mutation=7;mutated=false;bad_notifications=bad_removals=0;
   for(unsigned i=0;i<8;++i){construct(players[i]);ids[i].assign(2048,static_cast<wchar_t>(L'a'+i));borrow_id(i);field<void*>(sys,8+4*i)=players[i];field<unsigned>(players[i],0x20)=i==0?4:0;field<unsigned>(players[i],0xa0)=1;}
   // Both wrappers must have live captured batches before either first callback returns.
   run_pulse();require(mutated&&allocations==0&&field<unsigned>(sys,4)==0&&!bad_notifications&&!bad_removals);
   for(bool value:notified)require(value);
   ++overlap_completed[lane];
  }
 };
 std::thread first(overlap_worker,0),second(overlap_worker,1);first.join();second.join();
 for(auto& round:overlap_events)for(auto event:round)require(CloseHandle(event));
 require(overlap_completed[0]==overlap_rounds&&overlap_completed[1]==overlap_rounds);
 check_wrap_cases(manager);
 manager.remove("timeout_identity");for(auto& r:requests)require(memcmp(image+r.rva,r.expected.data(),r.expected.size())==0);
 require(memcmp(image+0x1af8b,local_drop.data(),local_drop.size())==0);
 image[requests[0].rva]=0x90;bool refused=false;try{manager.validate(requests);}catch(const std::exception&){refused=true;}require(refused);
 std::cout<<"PASS timeout identity native matrix: cases="<<active_case<<" allocation_failure_recovery="<<allocation_cases<<" overlap_calls="<<overlap_completed[0]+overlap_completed[1]<<" native_unwind_cases="<<exception_cases<<"; rollback and wrong-byte refusal\nLIMIT: retained player storage, synthetic callbacks/codec, adapted strings/CRT; C++ callback throws through native check_pulse EH only; no SDK/game or asynchronous SEH proof; separate Sys objects in overlapping threads.\n";
 VirtualFree(image,0,MEM_RELEASE);return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}}
