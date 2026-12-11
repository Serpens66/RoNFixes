#include <Windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "lock-request-fixture.hpp"
#include "fixes/multiplayer_lock_order/module.hpp"
#include "fixes/multiplayer_start_attempt/lifecycle.hpp"
using B=unsigned char;
namespace start=rf::multiplayer_start_attempt;
static start::Lifecycle* tracking;
static start::Context tracked_context{1,2,L"lobby"};
template<class T>T& at(void* p,unsigned n){return *reinterpret_cast<T*>(static_cast<B*>(p)+n);}
static void need(bool b){if(!b){std::puts("FAIL lock probe");std::exit(2);}}
static B dto[0xd0],service[0x500];static int published;static long post_result,get_result;static unsigned successes,failures;static void* callback;
struct Fn{B data[40];};struct Task{B data[48];};
struct Pending{void* cb;int lock;};static std::vector<Pending> pending;static void* registered;
static void wide(void* p,wchar_t c){std::memset(p,0,24);at<wchar_t>(p,0)=c;at<unsigned>(p,16)=1;at<unsigned>(p,20)=7;}
static void* __fastcall getdto(void*,void*){return dto;}
static void* __fastcall copydto(void* self,void*,void* src){std::memcpy(self,src,0xd0);return self;}
static void __fastcall noop(void*,void*){}
static void* __fastcall bytes(void*,void*,void* out,void*,void*){std::memset(out,0,24);at<char>(out,0)='B';at<unsigned>(out,16)=1;at<unsigned>(out,20)=15;return out;}
static bool __cdecl equal(const char* a,unsigned n,const char* b,unsigned m){return n==m && !std::memcmp(a,b,n);}
static void* __fastcall cbcopy(void* self,void*,void*){return self;}
static void __fastcall cbdelete(void*,void*,int){}
static void __fastcall cbcall(void* self,void*,int* result){if(tracking && tracking->claim(reinterpret_cast<std::uintptr_t>(self),tracked_context)!=start::Delivery::accepted)return;if(*result<0)++failures;else ++successes;}
static void* __fastcall outercopy(void* self,void*,void*){void* out=std::malloc(56);need(out);std::memcpy(out,self,56);return out;}
static void __fastcall outerdelete(void* self,void*,int freeit){if(freeit)std::free(self);}
static unsigned __fastcall add(void*,void*,Task task){need(!registered);registered=at<void*>(task.data,36);return 77;}
static void __fastcall pop(void*,void*,unsigned token){need(token==77);std::free(registered);registered=nullptr;}
static long __stdcall getlock(void*,int* out){*out=published;return get_result;}
static long __stdcall post(void*,void*,void* update,void*,void* token){need(token==reinterpret_cast<void*>(77));need(registered);if(post_result<0)return post_result;auto desired=*at<int*>(update,12);pending.push_back({registered,desired});registered=nullptr;return 0;}
static void jump(B* p,void* dest){p[0]=0xe9;at<unsigned>(p,1)=static_cast<unsigned>(reinterpret_cast<uintptr_t>(dest)-reinterpret_cast<uintptr_t>(p+5));}
int main(){
 auto image=static_cast<B*>(VirtualAlloc(nullptr,0xc0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));need(image);
 std::memcpy(image+0x35a90,lock_bytes,sizeof(lock_bytes));std::memcpy(image+0x38470,complete_bytes,sizeof(complete_bytes));
 for(auto r:lock_relocs)at<unsigned>(image,r)+=reinterpret_cast<unsigned>(image)-0x10000000;
 for(auto r:complete_relocs)at<unsigned>(image,r)+=reinterpret_cast<unsigned>(image)-0x10000000;
 jump(image+0x878d5,reinterpret_cast<void*>(std::memset));jump(image+0x4050,reinterpret_cast<void*>(getdto));jump(image+0xcfa0,reinterpret_cast<void*>(copydto));
 for(auto r:{0x3c1b0,0x3c0f0,0x4ad0,0x86488})jump(image+r,reinterpret_cast<void*>(noop));
 jump(image+0x3c380,reinterpret_cast<void*>(bytes));jump(image+0x9320,reinterpret_cast<void*>(equal));
 jump(image+0x86496,reinterpret_cast<void*>(std::malloc));jump(image+0x864c6,reinterpret_cast<void*>(std::free));
 jump(image+0x39000,reinterpret_cast<void*>(add));jump(image+0x39360,reinterpret_cast<void*>(pop));
 at<void*>(image,0x981fc)=reinterpret_cast<void*>(getlock);at<void*>(image,0x981d4)=reinterpret_cast<void*>(post);
 at<void*>(image,0x9c6e4)=reinterpret_cast<void*>(outercopy);at<void*>(image,0x9c6f4)=reinterpret_cast<void*>(outerdelete);
 void* cbvt[5]={reinterpret_cast<void*>(cbcopy),reinterpret_cast<void*>(cbcopy),reinterpret_cast<void*>(cbcall),nullptr,reinterpret_cast<void*>(cbdelete)};
 void* cb=cbvt;callback=&cb;Fn fn{};at<void*>(fn.data,36)=callback;
 wide(dto,L'A');wide(dto+24,L'B');B id[24];wide(id,L'A');const char* owner="B";
 using Request=void(__thiscall*)(void*,void*,void*,bool,Fn);auto request=reinterpret_cast<Request>(image+0x35a90);
 using Complete=void(__thiscall*)(void*,void**,int*);auto complete=reinterpret_cast<Complete>(image+0x38470);
 FlushInstructionCache(GetCurrentProcess(),image,0xc0000);
 auto spec=rf::multiplayer_lock_order::hooks_at(reinterpret_cast<std::uintptr_t>(image));
 rf::HookManager manager(image,0xc0000);
 bool rejected=false;try{manager.install_test_failure("lock_order",spec,0);}catch(const std::exception&){rejected=true;}
 need(rejected && manager.count()==0 && !std::memcmp(image+spec[0].rva,spec[0].expected.data(),spec[0].expected.size()));
 unsigned cases=0,lost_intents=0;
 auto finish=[&](bool success){
  need(!pending.empty());auto task=pending.front();pending.erase(pending.begin());
  if(success)published=task.lock;
  int state[2]={0,0};void* statep=state;int hr=success?0:-1;
  const auto receiver=reinterpret_cast<std::uintptr_t>(at<void*>(task.cb,0x34));
  // Model the existing outer guard: stale callbacks cannot clear pending state
  // or reach the original completion. SDK publication has already happened.
  if(!tracking || tracking->inspect(receiver,tracked_context)==start::Delivery::accepted)
      complete(task.cb,&statep,&hr);
  std::free(task.cb);
 };
 for(int initial:{0,1})for(bool delayed:{false,true})for(bool succeeds:{false,true}){
  published=initial;successes=failures=0;std::memset(service,0,sizeof(service));
  request(service,&owner,id,!initial,fn);need(pending.size()==1 && successes==0 && service[0x498]==1);
  if(!delayed)finish(succeeds);
  const auto before=successes;
  request(service,&owner,id,initial!=0,fn);
  const bool skipped=delayed || !succeeds;
  need(successes==before+(skipped?1u:0u));
  need(pending.size()==(delayed || succeeds?1u:0u));
  if(delayed)finish(succeeds);else if(succeeds)finish(true);
  const bool lost=delayed && succeeds;
  need(published==(lost?!initial:initial));
  need(successes==(succeeds?2u:1u) && failures==(succeeds?0u:1u) && service[0x498]==0);
  if(lost)++lost_intents;++cases;
 }
 need(cases==8 && lost_intents==2);
 unsigned cleared_while_pending=0;
 for(int initial:{0,1}){
  published=initial;successes=failures=0;std::memset(service,0,sizeof(service));
  request(service,&owner,id,!initial,fn);
  request(service,&owner,id,!initial,fn);
  need(pending.size()==2 && service[0x498]==1);
  finish(false);
  need(pending.size()==1 && service[0x498]==0 && failures==1);
  request(service,&owner,id,initial!=0,fn);
  need(pending.size()==1 && successes==1 && service[0x498]==0);
  finish(true);
  need(published!=initial && successes==2 && failures==1);++cleared_while_pending;
 }
 need(cleared_while_pending==2);
 std::printf("PASS shared flag: %u cases leave a pending lock request with m_isUpdating=false; latest opposite request still skipped\n",cleared_while_pending);

 // Candidate removes only the cached-value success shortcut.
 need(image[0x35c7a]==0x75 && image[0x35c7b]==0x14);
 manager.install("lock_order",spec);need(manager.count()==1);
 unsigned candidate_cases=0;
 for(int initial:{0,1})for(bool delayed:{false,true})for(bool first_ok:{false,true})for(bool last_ok:{false,true}){
  published=initial;successes=failures=0;std::memset(service,0,sizeof(service));
  request(service,&owner,id,!initial,fn);need(pending.size()==1 && successes==0);
  if(!delayed)finish(first_ok);
  const auto before=successes;request(service,&owner,id,initial!=0,fn);
  need(successes==before && pending.size()==(delayed?2u:1u));
  if(delayed)finish(first_ok);
  finish(last_ok);
  need(published==(last_ok?initial:(first_ok?!initial:initial)));
  need(successes==unsigned(first_ok)+unsigned(last_ok) && failures==2-successes && !registered);++candidate_cases;
 }
 for(int initial:{0,1})for(unsigned error:{0u,1u,2u,3u}){
  published=initial;successes=failures=0;std::memset(service,0,sizeof(service));
  post_result=error==1?-1:0;get_result=error==2?-1:0;owner=error==3?"C":"B";
  request(service,&owner,id,initial!=0,fn);
  if(error){need(pending.empty() && failures==1 && successes==0 && !registered);}
  else{need(pending.size()==1 && successes==0);finish(true);need(successes==1 && published==initial);}
  need(service[0x498]==0);++candidate_cases;
 }
 owner="B";post_result=get_result=0;
 for(int initial:{0,1}){
  published=initial;successes=failures=0;std::memset(service,0,sizeof(service));
  request(service,&owner,id,!initial,fn);request(service,&owner,id,!initial,fn);finish(false);
  need(pending.size()==1 && service[0x498]==0);
  request(service,&owner,id,initial!=0,fn);need(pending.size()==2 && successes==0);
  finish(true);finish(true);need(published==initial && successes==2 && failures==1);++candidate_cases;
 }
 need(candidate_cases==26);
 std::printf("PASS direct lock candidate: %u cases; queued latest intent, no-op completion, getter/owner/post errors and cleared shared flag\n",candidate_cases);
 unsigned tracked_cases=0;
 for(int initial:{0,1})for(bool leave:{false,true})for(bool first_ok:{false,true})for(bool last_ok:{false,true}){
  start::Lifecycle life;tracking=&life;published=initial;successes=failures=0;std::memset(service,0,sizeof(service));
  void* old_cb=cbvt;void* new_cb=cbvt;
  auto first_kind=initial?start::Kind::cancel:start::Kind::start;
  auto last_kind=initial?start::Kind::start:start::Kind::cancel;
  auto first=life.begin(tracked_context,first_kind);
  need(life.bind(reinterpret_cast<std::uintptr_t>(&old_cb),first));
  Fn old_fn{};at<void*>(old_fn.data,36)=&old_cb;
  request(service,&owner,id,!initial,old_fn);
  auto last=life.begin(tracked_context,last_kind);
  need(life.bind(reinterpret_cast<std::uintptr_t>(&new_cb),last));
  Fn new_fn{};at<void*>(new_fn.data,36)=&new_cb;
  request(service,&owner,id,initial!=0,new_fn);need(pending.size()==2);
  if(leave)life.leave_or_stop(tracked_context.service);
  finish(first_ok);need(successes==0 && failures==0 && service[0x498]==1);
  finish(last_ok);
  need(successes==unsigned(!leave && last_ok) && failures==unsigned(!leave && !last_ok));
  if(!leave)need(service[0x498]==0);
  need(pending.empty());tracking=nullptr;++tracked_cases;
 }
 need(tracked_cases==16);
 std::printf("PASS lock ordering with lifecycle policy: %u sequences; obsolete/retired UI results suppressed, newest completion preserved\n",tracked_cases);
 manager.remove("lock_order");
 need(manager.count()==0 && !std::memcmp(image+spec[0].rva,spec[0].expected.data(),spec[0].expected.size()));
 // After removal the native no-op path must again return synchronously.
 published=0;successes=failures=0;request(service,&owner,id,false,fn);
 need(successes==1 && pending.empty());
 VirtualFree(image,0,MEM_RELEASE);
 std::printf("PASS original SetGameLobbyLock: %u opposite-request sequences; two delayed-success cases lose the latest requested state\n",cases);
 std::puts("LIMIT: original request/completion bodies; DTO/string/allocation/dispatcher/SDK adapters; delayed publication is controlled, not a live SDK timing proof.");
}
