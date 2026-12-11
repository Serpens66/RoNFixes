#include "fixes/multiplayer_creation_attempt/cleanup.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <thread>
#include "creation_cleanup_fixture.hpp"
using namespace rf::multiplayer_creation_attempt;
unsigned updates,assignments,throw_at;void* expected_proxy;bool bad;
void __fastcall clear_cache(void* self,void*,std::uintptr_t handle,bool chat) {
 if(self!=static_cast<unsigned char*>(expected_proxy)+0x88 || handle || chat)bad=true;
 ++updates;if(throw_at==1)throw 71;
}
void* __fastcall clear_invitation(void* self,void*,const wchar_t*,unsigned count) {
 if(self!=static_cast<unsigned char*>(expected_proxy)+0x480 || count)bad=true;
 ++assignments;if(throw_at==2)throw 72;return self;
}
void require(bool b){if(!b)throw std::runtime_error("native rollback cleanup contract");}
int main() {
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));if(!base)return 2;
 memcpy(base+0x372f0,clear_body,sizeof(clear_body));
 for(auto r:clear_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 auto jump=[&](unsigned r,void* dest){auto p=base+r;*p=0xe9;auto relative=std::uint32_t(reinterpret_cast<std::uintptr_t>(dest)-reinterpret_cast<std::uintptr_t>(p+5));memcpy(p+1,&relative,4);};
 jump(0xbc50,reinterpret_cast<void*>(clear_cache));jump(0x7b70,reinterpret_cast<void*>(clear_invitation));
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 try {
  unsigned cases=0;
  for(unsigned scenario=0;scenario<7;++scenario) {
   alignas(16) unsigned char service[0x900]{};auto proxy=service+0x2c8;expected_proxy=proxy;
   auto game=reinterpret_cast<unsigned*>(proxy+0x46c);auto chat=reinterpret_cast<unsigned*>(proxy+0x470);auto version=reinterpret_cast<unsigned*>(proxy+0x474);
   *game=0x20000026;*chat=0x20000046;*version=9;proxy[0x498]=1;
   auto identity=std::make_shared<Attempt>(1,reinterpret_cast<std::uintptr_t>(service));identity->bind_handle(*game);
   RollbackLedger ledger;require(ledger.bind_owner(identity)&&ledger.prepare(identity,1));
   require(ledger.submitted(1,0));if(scenario!=1)require(ledger.completed(1,*game));
   if(scenario==2){auto newer=std::make_shared<Attempt>(2,identity->service);newer->bind_handle(*game);require(ledger.bind_owner(newer));}
   if(scenario==3)*game=0x20000066;
   updates=assignments=0;bad=false;throw_at=scenario>=5?scenario-4:0;
   auto native=reinterpret_cast<ClearLobby>(base+0x372f0);ClearResult result{};
   auto owner=GetCurrentThreadId();
   if(scenario==4){std::thread wrong([&]{result=clear_completed(ledger,1,proxy,native,owner);});wrong.join();}
   else result=clear_completed(ledger,1,proxy,native,owner);
   if(scenario==0)require(result==ClearResult::cleared && !*game && !*version && !proxy[0x498] && updates==1 && assignments==1 && ledger.state(1)->cleaned);
   else if(scenario==1||scenario==2)require(result==ClearResult::not_ready && !updates && !assignments && !ledger.state(1)->cleaned);
   else if(scenario==3)require(result==ClearResult::not_current && !updates && !assignments);
   else if(scenario==4)require(result==ClearResult::wrong_thread && !updates && !assignments);
   else require(result==ClearResult::clear_failed && updates==1 && !ledger.state(1)->cleaned);
   require(!bad && *chat==0x20000046);++cases;
  }
  VirtualFree(base,0,MEM_RELEASE);
  std::cout<<"PASS "<<cases<<" original ClearLobbyData scenarios: confirmed cleanup, pending/stale/changed-handle/thread rejection, native callee exceptions; chat preserved. Cache/string callees stubbed; no SDK or full game execution.\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
