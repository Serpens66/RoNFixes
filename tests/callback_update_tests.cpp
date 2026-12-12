#include "fixes/features.hpp"
#include "fixes/multiplayer_update_completion/native.hpp"
#include "fixes/multiplayer_callback_lifetime/module.hpp"
#include "fixes/multiplayer_event_batch/module.hpp"
#include "callback_context_fixture.hpp"
#include "callback_update_fixture.hpp"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <new>
// Test-only fault injection: arm immediately after SDK event acquisition.
bool fail_next_new,inject_snapshot;std::size_t failed_new_size;
void* operator new(std::size_t n){
 if(fail_next_new){fail_next_new=false;failed_new_size=n;throw std::bad_alloc();}
 if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();
}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
using byte=unsigned char;
extern "C" {uintptr_t callback_update_original_handler;void callback_update_handler();void __CxxFrameHandler3();}
struct Allocation {void* p;unsigned bytes;};std::vector<Allocation> allocations;
byte* image;void* context;void* target;void* event;void* events[1];bool fail;unsigned heap,calls,destroys,deletes,queues,finishes,pops,guards;
unsigned finish_mode,nested_case,start_mode;bool in_nested,allocation_fail;void* active_sys;
void invoke(void* sys);
template<class T>T& at(void* p,unsigned n){return *reinterpret_cast<T*>(static_cast<byte*>(p)+n);}
void check(bool b,int line){if(!b){std::printf("FAIL line %d\n",line);ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
#include "pf_batch_harness.hpp"
void* sdk_manager;
void jump(unsigned r,void* t){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(t)-reinterpret_cast<uintptr_t>(image+r+5));}
__declspec(naked) void guard(){__asm ret}
long __stdcall start(void*,unsigned* n,void*** out){if(sdk_manager){const auto hr=pf_test::start(sdk_manager,n,out);if(inject_snapshot)fail_next_new=true;return hr;}if(start_mode==1)return -1;if(start_mode==2)throw 311;if(start_mode==3){*n=0;*out=nullptr;return 0;}*n=in_nested&&nested_case==1?0:1;if(in_nested)events[0]=*n?event:nullptr;*out=events;return 0;}
long __stdcall finish(void*,unsigned n,void** out){require((start_mode==3||(in_nested&&nested_case==1))?n==0:(n==1&&out&&out[0]==event));++finishes;if(sdk_manager)return pf_test::finish(sdk_manager,n,out);if(!in_nested&&finish_mode==2)throw 233;return !in_nested&&finish_mode==1?-1:0;}
unsigned __cdecl hash_type(void*){return 0;}
void* __fastcall lookup(void*,void*,void* out,void*,unsigned){std::memset(out,0,8);return out;}
void* __fastcall pop(void*,void*,void* p){require(p==context);++pops;return context;}
void* __cdecl allocate(unsigned n){require(n&&n<4096);if(allocation_fail)throw 411;auto p=std::calloc(1,n);require(p);allocations.push_back({p,n});return p;}
void __fastcall tick(void*,void*){}
void __fastcall call(void* p,void*,void* e,void* result){require(p==target&&at<void*>(e,0)==event&&at<unsigned>(result,0)==0x40200);++calls;
 if(nested_case&&!in_nested){
  // A second Context and event share the SDK output array, but not ownership.
  byte ctx[0x38]{},external[4]{},ev[32]{};
  struct Restore{void* c=context;void* t=target;void* e=event;bool f=fail;
   ~Restore(){context=c;target=t;event=e;fail=f;in_nested=false;}} restore;
  if(nested_case>=2){
   context=ctx;target=heap?static_cast<void*>(external):ctx;event=ev;
   at<void*>(target,0)=at<void*>(restore.t,0);at<void*>(ctx,0x24)=target;
   const bool deferred=at<unsigned>(restore.e,0)==8;
   at<unsigned>(ev,0)=deferred?8:0;at<void*>(ev,deferred?0x14:8)=ctx;ctx[0x28]=deferred?4:0;
  }
  fail=nested_case==3;in_nested=true;invoke(active_sys);
 }
 if(fail)throw 177;}
void __fastcall destroy(void* p,void*,unsigned h){require(p==target&&h==heap);++destroys;}
void __cdecl release(void* p,unsigned n){
 if(p==context){require(n==0x38&&at<void*>(p,0x24)==nullptr);++deletes;return;}
 for(auto& a:allocations)if(a.p==p){require(a.bytes==n);if(n==8)++queues;std::free(p);a.p=nullptr;return;}
 require(false);
}
struct Guard{~Guard(){++guards;}};
__declspec(noinline) void invoke(void* sys){Guard g;reinterpret_cast<void(__thiscall*)(void*)>(image+0x31500)(sys);}
int main(){
 require(!rf::Config{}.enabled("multiplayer_callback_lifetime")&&!rf::Config{}.enabled("multiplayer_event_batch"));
 for(unsigned mask=0;mask<4;++mask){
  const std::string cfg=std::string("[fixes]\nmultiplayer_callback_lifetime=")+(mask&1?"true":"false")+"\nmultiplayer_event_batch="+(mask&2?"true":"false")+"\n";
  bool rejected=false;try{auto parsed=rf::parse_config(cfg);rf::multiplayer_fixes::validate_dependencies(parsed);require(parsed.enabled("multiplayer_callback_lifetime")==bool(mask&1)&&parsed.enabled("multiplayer_event_batch")==bool(mask&2));}catch(const std::exception&){rejected=true;}
  require(rejected==(mask==2));
 }

 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto& s:update_segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 for(auto r:update_relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 callback_update_original_handler=reinterpret_cast<uintptr_t>(image+0x8cced);at<void*>(image,0x31519)=reinterpret_cast<void*>(callback_update_handler);
 jump(0x8789f,reinterpret_cast<void*>(__CxxFrameHandler3));jump(0x86488,reinterpret_cast<void*>(guard));
 at<void*>(image,0x981b8)=reinterpret_cast<void*>(start);at<void*>(image,0x981b0)=reinterpret_cast<void*>(finish);at<void*>(image,0x98234)=reinterpret_cast<void*>(hash_type);
 jump(0x38b00,reinterpret_cast<void*>(lookup));jump(0x39360,reinterpret_cast<void*>(pop));jump(0x86496,reinterpret_cast<void*>(allocate));jump(0x864c6,reinterpret_cast<void*>(release));
 jump(0x878cf,reinterpret_cast<void*>(std::memmove));jump(0x878d5,reinterpret_cast<void*>(std::memset));
 for(auto r:{0x39170u,0x37880u,0x35f90u})jump(r,reinterpret_cast<void*>(tick));
 rf::HookManager manager(image,0xc0000);auto hooks=rf::multiplayer_callback_lifetime::hooks_at(reinterpret_cast<uintptr_t>(image));
 auto batches=rf::multiplayer_event_batch::hooks_at(reinterpret_cast<uintptr_t>(image));
 pf_test::initialize();
 unsigned cases=0;
 for(unsigned enabled=0;enabled<3;++enabled){if(enabled==1)manager.install("lifetime",hooks);if(enabled==2)manager.install("batch",batches);
  for(finish_mode=0;finish_mode<(enabled==2?3u:1u);++finish_mode)for(unsigned nested=0;nested<(enabled==2?4u:1u);++nested)for(unsigned deferred=0;deferred<2;++deferred)for(heap=0;heap<2;++heap)for(unsigned throws=0;throws<2;++throws){
   byte sys[0x500]{},ctx[0x38]{},external[4]{},ev[32]{};void* vt[5]{};vt[2]=reinterpret_cast<void*>(call);vt[4]=reinterpret_cast<void*>(destroy);
   nested_case=nested;in_nested=false;active_sys=sys;context=ctx;target=heap?static_cast<void*>(external):ctx;event=ev;events[0]=ev;at<void*>(ev,deferred?0x14:8)=ctx;at<unsigned>(ev,0)=deferred?8:0;
   at<void*>(target,0)=vt;at<void*>(ctx,0x24)=target;ctx[0x28]=deferred?4:0;
   calls=destroys=deletes=queues=finishes=pops=guards=0;fail=throws!=0;int caught=0;
   try{invoke(sys);}catch(int n){caught=n;}
   require(caught==((fail||nested==3)?177:(finish_mode==2?233:0))&&calls==1+unsigned(nested>=2)&&pops==calls&&guards==1+unsigned(nested!=0)&&queues==guards);
   require(finishes==unsigned(!fail||enabled==2)+unsigned(nested!=0));
   require(destroys==unsigned(!fail||enabled)+unsigned(nested>=2)&&deletes==destroys);for(auto& a:allocations)require(a.p==nullptr);allocations.clear();++cases;
  }
  for(unsigned boundary=1;boundary<=4;++boundary){
   byte sys[0x500]{},ev[32]{};
   start_mode=boundary==4?0:boundary;allocation_fail=boundary==4;
   nested_case=finish_mode=0;in_nested=fail=false;event=ev;events[0]=ev;context=nullptr;
   calls=destroys=deletes=queues=finishes=pops=guards=0;int caught=0;
   try{invoke(sys);}catch(int n){caught=n;}
   require(caught==(boundary==2?311:boundary==4?411:0));
   require(calls==0&&pops==0&&destroys==0&&deletes==0&&guards==1);
   require(finishes==unsigned(boundary==3||(boundary==4&&enabled==2)));
   require(queues==unsigned(boundary==3));for(auto& a:allocations)require(a.p==nullptr);allocations.clear();++cases;
  }
  start_mode=0;allocation_fail=false;
  for(heap=0;heap<2;++heap)for(unsigned throws=0;throws<2;++throws){
   pf_test::Manager sdk;byte sys[0x500]{},ctx[0x38]{},external[4]{};
   void* vt[5]{};vt[2]=reinterpret_cast<void*>(call);vt[4]=reinterpret_cast<void*>(destroy);
   sdk_manager=sdk.data;at<void*>(sys,0x468)=sdk.data;event=sdk.node+8;context=ctx;
   target=heap?static_cast<void*>(external):ctx;at<void*>(event,8)=ctx;
   at<void*>(target,0)=vt;at<void*>(ctx,0x24)=target;
   nested_case=finish_mode=0;in_nested=false;fail=throws!=0;
   calls=destroys=deletes=queues=finishes=pops=guards=0;int caught=0;
   try{invoke(sys);}catch(int n){caught=n;}
   const unsigned done=unsigned(!fail||enabled==2);
   require(caught==(fail?177:0)&&calls==1&&pops==1&&guards==1&&queues==1);
   require(destroys==unsigned(!fail||enabled)&&deletes==destroys&&finishes==done);
   require(pf_test::prepared==1&&pf_test::completed==done&&pf_test::released==done);
   require(pf_test::count(sdk.data+0x38)==0&&pf_test::count(sdk.data+0x40)==1-done&&pf_test::count(sdk.data+0x48)==done);
   for(auto& a:allocations)require(a.p==nullptr);allocations.clear();
   // Explicit test cleanup only after asserting the retained vanilla node.
   if(!done){void* saved=event;pf_test::finish(sdk.data,1,&saved);}
   sdk_manager=nullptr;++cases;
  }
 }
 {
  pf_test::Manager sdk;byte sys[0x500]{};
  sdk_manager=sdk.data;at<void*>(sys,0x468)=sdk.data;event=sdk.node+8;
  calls=destroys=deletes=queues=finishes=pops=guards=0;
  inject_snapshot=true;bool caught=false;
  try{invoke(sys);}catch(const std::bad_alloc&){caught=true;}
  inject_snapshot=false;
  require(caught&&!fail_next_new&&failed_new_size==sizeof(void*));
  require(calls==0&&pops==0&&destroys==0&&deletes==0&&queues==0&&guards==1&&finishes==1);
  require(pf_test::prepared==1&&pf_test::completed==1&&pf_test::released==1);
  require(pf_test::count(sdk.data+0x40)==0&&pf_test::count(sdk.data+0x48)==1);
  sdk_manager=nullptr;++cases;
 }
 manager.remove("batch");for(auto& h:batches)require(std::memcmp(image+h.rva,h.expected.data(),h.expected.size())==0);
 {
  struct Observer:rf::multiplayer_update_completion::NativeObserver {
   unsigned drained{};bool fail_drain{};
   void captured(void*) noexcept override{} void copied(void*,void*) noexcept override{}
   void destroying(void*) noexcept override{} bool completion(void*,void**,std::int32_t*) override{return false;}
   void after_update(void*) override{require(finishes==1);++drained;if(fail_drain)throw 711;}
  } observer;
  rf::multiplayer_update_completion::prepare_native(reinterpret_cast<uintptr_t>(image),&observer);
  auto pump=rf::multiplayer_update_completion::native_hooks().back();
  auto composed=rf::multiplayer_event_batch::composed_hooks_at(reinterpret_cast<uintptr_t>(image),pump);
  manager.install("composed_batch",composed);
  for(unsigned mode=0;mode<3;++mode){
   pf_test::Manager sdk;byte sys[0x500]{},ctx[0x38]{};void* vt[5]{};
   vt[2]=reinterpret_cast<void*>(call);vt[4]=reinterpret_cast<void*>(destroy);
   sdk_manager=sdk.data;at<void*>(sys,0x468)=sdk.data;event=sdk.node+8;context=target=ctx;
   at<void*>(event,8)=ctx;at<void*>(target,0)=vt;at<void*>(ctx,0x24)=target;
   heap=nested_case=finish_mode=0;in_nested=false;fail=mode==1;observer.fail_drain=mode==2;observer.drained=0;
   calls=destroys=deletes=queues=finishes=pops=guards=0;int caught=0;
   try{invoke(sys);}catch(int n){caught=n;}
   require(caught==(mode==1?177:mode==2?711:0)&&observer.drained==unsigned(mode!=1));
   require(calls==1&&pops==1&&destroys==1&&deletes==1&&queues==1&&finishes==1&&guards==1);
   require(pf_test::completed==1&&pf_test::released==1&&pf_test::count(sdk.data+0x40)==0);
   for(auto& a:allocations)require(a.p==nullptr);allocations.clear();sdk_manager=nullptr;++cases;
  }
  manager.remove("composed_batch");require(*pump.original_out==nullptr);
  for(auto& h:composed)require(std::memcmp(image+h.rva,h.expected.data(),h.expected.size())==0);
 }
 manager.remove("lifetime");for(auto& h:hooks)require(std::memcmp(image+h.rva,h.expected.data(),h.expected.size())==0);
 VirtualFree(pf_test::image,0,MEM_RELEASE);
 VirtualFree(image,0,MEM_RELEASE);
 std::printf("PASS %u original Update/EH cases: vanilla leak reproduced; candidate cleanup once; original exception and native queue unwind preserved.\n",cases);
 std::puts("LIMIT immediate and deferred completion routes; service/callable dependencies adapted; native queue allocation paths below 4096 bytes; batch candidate completes on exception; nested empty/nonempty and throwing Update; shared SDK array overwritten; failing/throwing Finish adapters; Start failure/throw and pre-queue allocator exception covered; 12 immediate-path cases and snapshot bad_alloc use original SDK manager lists; SDK payload/handle dependencies still adapted.");
}
