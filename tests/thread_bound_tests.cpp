#include "core/platform.hpp"
#include "fixes/multiplayer_creation_attempt/thread_bound.hpp"
#include <windows.h>
#include <thread>
#include <chrono>
#include <barrier>
#include <iostream>
#include <stdexcept>
using namespace rf::multiplayer_creation_attempt;
unsigned leaves,clears;std::uintptr_t context;bool bad;
void require(bool x){if(!x)throw std::runtime_error("thread binding contract");}
std::int32_t __stdcall leave(std::uintptr_t handle,const EntityKey*,void* ctx){++leaves;context=reinterpret_cast<std::uintptr_t>(ctx);if(handle!=17)bad=true;return 0;}
void __fastcall clear(void* proxy,void*,std::uintptr_t handle){++clears;auto slot=reinterpret_cast<std::uintptr_t*>(static_cast<unsigned char*>(proxy)+0x46c);if(*slot!=handle)bad=true;*slot=0;}
void stress_retirement(){
 alignas(16) unsigned char storage[0x900]{},other[0x900]{};
 const auto address=reinterpret_cast<std::uintptr_t>(storage);
 auto slot=reinterpret_cast<std::uintptr_t*>(storage+0x208);
 std::uintptr_t block[]={1234,1,1,5678};
 slot[0]=block[3];slot[1]=reinterpret_cast<std::uintptr_t>(block);
 *reinterpret_cast<std::uintptr_t*>(storage+0x734)=17;
 *reinterpret_cast<std::uintptr_t*>(other+0x734)=17;
 CreationBridge bridge(GetCurrentThreadId(),leave,reinterpret_cast<ClearLobby>(clear),block[0]);
 EntityKey key{"player","type"};
 auto survivor=std::make_shared<Attempt>(1,reinterpret_cast<std::uintptr_t>(other));
 survivor->bind_handle(17);bridge.started(survivor);bridge.bound(survivor,&key);
 const auto start=std::chrono::steady_clock::now();
 Identity late;
 for(unsigned i=1;i<=10000;++i){
  auto a=std::make_shared<Attempt>(i,address);a->bind_handle(17);
  bridge.started(a);bridge.bound(a,&key);bridge.network_bound(a,slot);
  if(late){bridge.client_failed(late);require(!bridge.accepts(late));}
  require(bridge.accepts(a)&&block[2]==2);
  std::weak_ptr<Attempt> old=late;
  if(i==10000)bridge.retiring(address);
  else {
   const auto clearing=bridge.clearing(address+0x2c8,17);
   require(clearing==a);
   bridge.cleared(clearing); // A nonzero game handle is not proof of completion.
   require(bridge.accepts(a)&&block[2]==2);
   *reinterpret_cast<std::uintptr_t*>(storage+0x734)=0;
   bridge.cleared(clearing);
   *reinterpret_cast<std::uintptr_t*>(storage+0x734)=17;
  }
  late=a;
  require(old.expired()&&block[2]==1&&!bridge.accepts(a)&&bridge.accepts(survivor));
 }
 require(bridge.healthy()&&!leaves&&!clears);
 std::cout<<"9999 lobby clears and one service retirement, zero older attempts retained, weak count restored each time, elapsed_us="
          <<std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count()<<'\n';
}
int main(){try{
 stress_retirement();
 const auto log=std::filesystem::path("thread-bound-health.log");std::filesystem::remove(log);rf::configure_runtime_log(log);
 auto cleaner=reinterpret_cast<ClearLobby>(clear);auto bootstrap=GetCurrentThreadId();
 alignas(16) unsigned char service[0x900]{};auto address=reinterpret_cast<std::uintptr_t>(service);auto game=reinterpret_cast<std::uintptr_t*>(service+0x734);EntityKey key{"id","type"};
 ThreadBoundObserver delayed(leave,cleaner);require(!delayed.owner_thread());delayed.event(0,nullptr);require(delayed.accepts({})&&delayed.healthy());
 unsigned long worker_id=0;bool worker_ok=false;
 std::thread worker([&]{
  worker_id=GetCurrentThreadId();auto a=std::make_shared<Attempt>(1,address);*game=17;a->bind_handle(17);
  delayed.started(a);delayed.started(a);delayed.bound(a,&key);delayed.update_failed(a,-1);
  std::uintptr_t event[]={6,17,0,context};delayed.event(address+0x2c8,event);
  worker_ok=delayed.healthy()&&delayed.owner_thread()==worker_id&&!delayed.accepts(a)&&!*game;
 });worker.join();require(worker_ok&&worker_id!=bootstrap&&leaves==1&&clears==1&&!bad);
 auto old=delayed.owner_thread();delayed.started(std::make_shared<Attempt>(2,address));delayed.party_failed({});require(!delayed.healthy()&&delayed.owner_thread()==old&&leaves==1);
 ThreadBoundObserver normal(leave,cleaner);
 for(unsigned generation:{1u,2u}){
  auto a=std::make_shared<Attempt>(generation,address);*game=17;a->bind_handle(17);normal.started(a);normal.bound(a,&key);require(normal.accepts(a));
  normal.party_failed(a);normal.update_failed(a,-1);std::uintptr_t event[]={6,17,0,context};normal.event(address+0x2c8,event);require(!*game&&normal.healthy());
 }
 require(leaves==3&&clears==3&&!bad&&normal.owner_thread()==bootstrap);
 ThreadBoundObserver missing(leave,cleaner);missing.bound(std::make_shared<Attempt>(1,address),&key);require(!missing.healthy()&&!missing.owner_thread()&&leaves==3);
 ThreadBoundObserver raced(leave,cleaner);std::barrier rendezvous(2);unsigned long ids[2]{};
 auto enter=[&](unsigned i){ids[i]=GetCurrentThreadId();rendezvous.arrive_and_wait();raced.started(std::make_shared<Attempt>(i+1,address));rendezvous.arrive_and_wait();};
 std::thread first(enter,0),second(enter,1);first.join();second.join();require(ids[0]!=ids[1]&&!raced.healthy()&&(raced.owner_thread()==ids[0]||raced.owner_thread()==ids[1])&&leaves==3);
 // A retired root must be rejected even before SDK handle binding.
 ThreadBoundObserver retired(leave,cleaner);
 auto memory=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x1000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));require(memory!=nullptr);
 auto dead=reinterpret_cast<std::uintptr_t>(memory);auto slot=reinterpret_cast<std::uintptr_t*>(memory+0x734);*slot=17;
 auto pending=std::make_shared<Attempt>(1,dead);retired.started(pending);retired.retiring(dead);
 require(!retired.accepts(pending));pending->bind_handle(17);retired.bound(pending,&key);retired.party_failed(pending);require(leaves==3&&retired.healthy());
 // A newer attempt is valid at the same address; retain its submitted context on stop.
 auto active=std::make_shared<Attempt>(2,dead);active->bind_handle(17);retired.started(active);retired.bound(active,&key);require(retired.accepts(active));retired.party_failed(active);require(leaves==4);
 auto retained=context;retired.retiring(dead);retired.retiring(dead);require(VirtualFree(memory,0,MEM_RELEASE)!=0);
 require(!retired.accepts(active)&&!retired.accepts(pending));retired.bound(pending,&key);retired.party_failed(active);retired.cleared(active);retired.network_bound(active,reinterpret_cast<const std::uintptr_t*>(dead+0x208));
 std::uintptr_t late[]={6,17,0,retained};retired.event(dead+0x2c8,late);retired.event(dead+0x2c8,late);
 require(retired.healthy()&&leaves==4&&clears==3&&!bad);
 // Clear returns before LeaveCompleted. A subsequent Join can reuse the same handle.
 CreationBridge reuse(bootstrap,leave,cleaner);
 auto prior=std::make_shared<Attempt>(3,address);prior->bind_handle(17);*game=17;
 reuse.started(prior);reuse.bound(prior,&key);reuse.party_failed(prior);
 require(leaves==5&&reuse.clearing(address+0x2c8,17)==prior);
 *game=0;reuse.cleared(prior);*game=17;
 std::uintptr_t delayed_leave[]={6,17,0,context};
 reuse.event(address+0x2c8,delayed_leave);reuse.event(address+0x2c8,delayed_leave);
 require(*game==17&&clears==3&&reuse.healthy()&&!reuse.accepts(prior));
 // The ledger cannot rebind an old generation; contexts stay reserved.
 RollbackLedger ledger;auto entry=std::make_shared<Attempt>(1,address);entry->bind_handle(17);require(ledger.bind_owner(entry)&&ledger.prepare(entry,123)&&ledger.submitted(123,0));ledger.retire_service(address);require(ledger.completed(123,17)&&!ledger.cleanup_candidate(123)&&!ledger.bind_owner(entry));
 auto next=std::make_shared<Attempt>(2,address);next->bind_handle(17);require(ledger.bind_owner(next)&&!ledger.prepare(next,123)&&ledger.prepare(next,124));
 auto logged=rf::read_file(log);std::string messages(logged.begin(),logged.end());
 std::size_t count=0,pos=0;while((pos=messages.find("protection degraded;",pos))!=std::string::npos){++count;++pos;}
 require(count==3&&messages.find("component=creation_thread operation=bound")!=std::string::npos
     &&messages.find("component=creation_thread operation=started")!=std::string::npos);
 std::cout<<"PASS delayed binding uses creation caller rather than bootstrap; same-thread repeats and subsequent attempts work; cross-thread use, racing roots and missing root are latched without SDK mutation. Retired pending roots, late completions after VirtualFree, repeated retirement and reserved contexts pass. PF leave/cache are stubs. Three failed observer instances each emit exactly one degradation log, including competing threads.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
