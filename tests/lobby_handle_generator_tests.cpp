#include "game/ee2024/build.hpp"
#include <windows.h>
#include "fixes/multiplayer_handle_uniqueness/module.hpp"
#include <thread>
#include <atomic>
#include <barrier>
#include <semaphore>
#include "fixes/multiplayer_handle_uniqueness/retry.hpp"
#include "hooks/manager.hpp"
#include <cstdint>
#include <unordered_map>
#include <stdexcept>
#include <iostream>
void check(bool value,const char* text){if(!value)throw std::runtime_error(text);}
struct Generator {SRWLOCK lock;std::uint32_t state;};
static_assert(sizeof(Generator)==8);
std::uintptr_t model(std::uint32_t& state){
 state=state*0x41c64e6du+0x3039u;auto low=(state>>15)&0xffffu;
 state=state*0x41c64e6du+0x3039u;auto high=(state>>15)&0xffffu;
 return (((low|(high<<16))&0xffffffu)<<5)|0x20000006u;
}
unsigned allocationCount,freeCount;std::atomic<unsigned> webCalls{},eventCalls{};std::barrier<>* entryBarrier{};void* freedRecords[2]{};std::uintptr_t recordPool[2][5]{};
void* allocate_node();
bool realWeb{};void* nativeWebInitialize{};
unsigned webOutstanding{},cacheOutstanding{},treeOutstanding{},queueOutstanding{},cleanupCalls{},closeCalls{},webMode{};
void* __cdecl allocate_web(unsigned size,unsigned kind){check((kind==7&&size==0x48)||(kind==5&&size==8),"web/cache allocation shape");if((webMode==8&&kind==7)||(webMode==9&&kind==5))return nullptr;auto p=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,size);check(p,"web/cache allocation");++(kind==7?webOutstanding:cacheOutstanding);return p;}
void __cdecl release_web(void* p,unsigned kind){auto& count=kind==7?webOutstanding:cacheOutstanding;check(count&&HeapFree(GetProcessHeap(),0,p),"web/cache release");--count;}
// Release the worker only after native cleanup enters its polling wait.
std::binary_semaphore callbackGate{0};std::thread callbackWorker;unsigned deferredCallbacks{};
void defer_callback(void(__stdcall* callback)(void*),void* context){check(!callbackWorker.joinable(),"one outstanding cleanup callback");callbackWorker=std::thread([=]{callbackGate.acquire();callback(context);});}
void __cdecl cleanup_wait(unsigned milliseconds){check(milliseconds==16&&callbackWorker.joinable(),"native cleanup waits before completion");callbackGate.release();callbackWorker.join();++deferredCallbacks;}
constexpr long initializationFailure=static_cast<long>(0x80004005u);
long __stdcall trace_level(unsigned n){check(n==3,"HTTP trace level");return webMode==3?initializationFailure:0;}
void __stdcall trace_callback(void* p){check(p,"HTTP trace callback");}
long __stdcall http_initialize(void* p){check(!p,"HTTP initialization argument");return webMode==4?initializationFailure:0;}
long __stdcall retry_allowed(void* p,unsigned n){check(!p&&n==1,"HTTP retry configuration");return webMode==5?initializationFailure:0;}
long __stdcall request_timeout(void* p,unsigned n){check(!p&&n==5,"HTTP timeout configuration");return webMode==6?initializationFailure:0;}
long __stdcall queue_create(unsigned a,unsigned b,void** out){check(a==1&&b==1&&!queueOutstanding,"task queue creation");if(webMode==7)return initializationFailure;++queueOutstanding;*out=(void*)0x12345678;return 0;}
void __stdcall queue_close(void* p){check(p==(void*)0x12345678&&queueOutstanding==1,"task queue close exactly once");--queueOutstanding;++closeCalls;}
long __stdcall async_status(void*,unsigned wait){check(wait==0,"nonblocking cleanup status");return 0;}
long __stdcall http_cleanup(void* block){++cleanupCalls;if(webMode==1)return static_cast<long>(0x80004005u);auto words=(std::uintptr_t*)block;auto callback=reinterpret_cast<void(__stdcall*)(void*)>(words[2]);if(webMode==10||webMode==12)defer_callback(callback,block);else callback(block);return 0;}
long __stdcall queue_terminate(void* q,unsigned wait,void* context,void(__stdcall* callback)(void*)){check(q==(void*)0x12345678&&wait==0,"task queue termination arguments");if(webMode==2)return static_cast<long>(0x80004005u);if(webMode==11||webMode==12)defer_callback(callback,context);else callback(context);return 0;}

void* __cdecl allocate_record(unsigned size,unsigned kind){if(kind==1){check(size==0x2c,"retry tree node size");++treeOutstanding;return HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,size);}if(kind==17){check(size==0x20c,"native node size");return allocate_node();}if(!(size==20&&kind==8&&allocationCount<2))std::cerr<<"unexpected allocation size="<<size<<" kind="<<kind<<" count="<<allocationCount<<"\n";check(size==20&&kind==8&&allocationCount<2,"external record allocation");return recordPool[allocationCount++];}
void release_node(void*);
void __cdecl release_record(void* p,unsigned kind){if(kind==1){check(treeOutstanding&&HeapFree(GetProcessHeap(),0,p),"retry tree node release");--treeOutstanding;return;}if(kind==17){release_node(p);return;}check(kind==8&&freeCount<2&&(p==recordPool[0]||p==recordPool[1]),"record release");freedRecords[freeCount++]=p;}
long __fastcall web_init(void* self,void*,void* callbacks){++webCalls;if(entryBarrier)entryBarrier->arrive_and_wait();return realWeb?reinterpret_cast<long(__thiscall*)(void*,void*)>(nativeWebInitialize)(self,callbacks):0;}
long __cdecl prepare_event(void*,std::uintptr_t,void** out){++eventCalls;*out=nullptr;return 0;}
alignas(4) unsigned char nodePool[64][0x20c]{};
unsigned nodeCount,nodeDestructs,nodeFrees,generationCalls,queueCalls,scenario;
std::uintptr_t oldHandle,newHandle;unsigned char* sdkBase;void* expectedA;void* expectedB;void* expectedC;void* expectedContext;
void release_node(void* p){check(nodeFrees<nodeCount&&p==nodePool[nodeFrees],"producer frees owned failed node in order");++nodeFrees;}
std::uintptr_t __fastcall generation_boundary(void*,void*){
 check(nodeDestructs==generationCalls&&nodeFrees==generationCalls,"cleanup completes before next generation");
 check(!webOutstanding&&!cacheOutstanding&&!treeOutstanding&&!queueOutstanding,"native web resources released before retry");
 ++generationCalls;return scenario==2||(scenario==0&&generationCalls==1)?oldHandle:newHandle;
}
void* nativeDestructor{};
void* allocate_node(){check(nodeCount<64,"bounded native node allocation");auto node=nodePool[nodeCount++];memset(node,0,0x20c);return node;}
void __fastcall destroy_node(void* self,void*){
 reinterpret_cast<void(__thiscall*)(void*)>(nativeDestructor)(self);
 ++nodeDestructs;
}
long __fastcall queue3(void*,void*,void* a,void* b,void* ctx){check(a==expectedA&&b==expectedB&&ctx==expectedContext,"three operation arguments preserved");++queueCalls;return scenario==1?static_cast<long>(0x800700b7u):0;}
long __fastcall queue4(void*,void*,void* a,void* b,void* c,void* ctx){check(c==expectedC,"fourth operation argument preserved");return queue3(nullptr,nullptr,a,b,ctx);}
void retry_contract(){
 using namespace rf::multiplayer_handle_uniqueness;constexpr long duplicate=static_cast<long>(duplicate_status);unsigned calls=0;
 check(retry_collision(1,2,[&]{++calls;return duplicate;})==duplicate&&calls==1,"unattributed same HRESULT not retried");
 calls=0;check(retry_collision(1,2,[&]{if(++calls==1){CollisionAttempt::rejected(1,2);return duplicate;}return 0L;})==0&&calls==2,"one attributable retry");
 for(unsigned mode=0;mode<4;++mode){calls=0;auto result=retry_collision(1,2,[&]{++calls;CollisionAttempt::rejected(mode==0?3:1,mode==1?3:2);if(mode==2)CollisionAttempt::rejected(1,2);return mode==3?-1L:duplicate;});check(calls==1&&result==(mode==3?-1L:duplicate),"mismatch ambiguous or other error not retried");}
 unsigned inner=0;calls=0;check(retry_collision(1,2,[&]{++calls;check(retry_collision(1,2,[&]{if(++inner==1){CollisionAttempt::rejected(1,2);return duplicate;}return 0L;})==0,"nested result");return duplicate;})==duplicate&&calls==1&&inner==2,"nested attribution does not leak");
 calls=0;check(retry_collision(1,2,[&]{++calls;CollisionAttempt::rejected(1,2);return duplicate;})==duplicate&&calls==maximum_attempts,"bounded repeated collision");
 bool caught=false;try{retry_collision(1,2,[&]()->long{CollisionAttempt::rejected(1,2);throw 17;});}catch(int v){caught=v==17;}check(caught,"exception propagates");
 calls=0;check(retry_collision(1,2,[&]{++calls;return duplicate;})==duplicate&&calls==1,"exception restores scope");
 std::cout<<"PASS10 retry attribution, nesting, exhaustion and exception cases\n";
}
int main(int argc,char**argv){try{
 retry_contract();
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto identity=rf::inspect_binary(path);
 check(identity.sha256=="3a6e7a0fadce8c9ddb5da8a571de4c58fb9f040faf6a5f68c9962d93e4c4fad8"&&identity.guid=="adb1a626-007f-4f2f-9970-b98f736401d8"&&identity.age==1&&identity.machine==0x14c,"exact PF identity");
 auto base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 auto generate=(std::uintptr_t(__thiscall*)(void*))(base+0x29de0);
 struct Case{unsigned seed,first,second;std::uintptr_t handle;};
 const Case cases[]={{0,8549,9502,0x2f6a4266},{1,1987,3032,0x39e168c6},{0x12345678,279,6516,0x3a20d646}};
 unsigned calls=0;
 for(auto c:cases){
  Generator g{SRWLOCK_INIT,c.seed};auto state=c.seed;std::unordered_map<std::uintptr_t,unsigned> seen;
  for(unsigned n=1;n<=c.second;++n){
   auto actual=generate(&g);++calls;check(actual==model(state)&&g.state==state,"original output and generator state match model");
   auto [pos,inserted]=seen.emplace(actual,n);
   check(inserted==(n!=c.second),"first recurrence position");
   if(!inserted)check(pos->second==c.first&&actual==c.handle,"exact repeated handle");
  }
  std::cout<<"seed "<<c.seed<<": repeated handle at "<<c.first<<" and "<<c.second<<'\n';
 }
 // Controlled live-record topology: this proves ambiguous lookup, not SDK admission reachability.
 auto find=(std::uintptr_t*(__thiscall*)(void*,std::uintptr_t))(base+0x4be10);
 auto addRef=(void(__thiscall*)(void*,std::uintptr_t))(base+0x4b9b0);
 auto release=(void(__thiscall*)(void*,std::uintptr_t))(base+0x4c920);
 for(auto c:cases){
  alignas(4) unsigned char manager[0x50]{};
  auto sentinel=reinterpret_cast<std::uintptr_t*>(manager+0x30);
  std::uintptr_t oldNode[5]{},newNode[5]{};
  sentinel[0]=(std::uintptr_t)newNode;sentinel[1]=(std::uintptr_t)oldNode;
  oldNode[0]=(std::uintptr_t)sentinel;oldNode[1]=(std::uintptr_t)newNode;
  newNode[0]=(std::uintptr_t)oldNode;newNode[1]=(std::uintptr_t)sentinel;
  oldNode[2]=c.handle^0x20;newNode[2]=c.handle;
  oldNode[3]=0x1111;newNode[3]=0x2222;
  check(find(manager,c.handle)==newNode+2,"unique lookup reaches newer record");
  oldNode[2]=c.handle;
  check(find(manager,c.handle)==oldNode+2,"equal handle resolves older record first");
  addRef(manager,c.handle);
  check(oldNode[4]==1&&newNode[4]==0,"equal handle increments older reference only");
  release(manager,c.handle);
  check(oldNode[4]==0&&newNode[4]==0&&manager[0x2d]==1,"release matches older record and marks zero transition");
 }
 std::cout<<"PASS three controlled duplicate-record lookup/refcount cases; no real lobby registration\n";
 rf::HookManager hooks(base,identity.image_size);
 auto activation=rf::multiplayer_handle_uniqueness::producer_hooks_at((std::uintptr_t)base);
 auto guard=rf::multiplayer_handle_uniqueness::hooks_at((std::uintptr_t)base);activation.insert(activation.end(),guard.begin(),guard.end());
 std::vector<std::vector<unsigned char>> originals;
 for(const auto& request:activation)originals.emplace_back(base+request.rva,base+request.rva+32);
 for(unsigned failure=0;failure<=activation.size();++failure){
  bool rejected=false;
  try{if(failure<activation.size())hooks.install_test_failure("collision_bundle",activation,failure);else hooks.install("collision_bundle",activation);}catch(const std::exception&){rejected=true;}
  check(rejected==(failure<activation.size()),"exact injected activation failure");
  if(!rejected){check(hooks.count()==6,"complete six-hook activation");hooks.remove("collision_bundle");}
  check(hooks.count()==0,"activation rollback empty");
  for(unsigned i=0;i<activation.size();++i){auto& request=activation[i];check(memcmp(base+request.rva,originals[i].data(),32)==0,"rollback restores native code");if(request.original_out)check(*request.original_out==nullptr,"rollback clears callable trampoline");}
 }
 std::cout<<"PASS six activation failure positions and complete activation/removal restore native bytes and trampolines\n";
 std::vector<rf::HookRequest> boundaries;
 for(auto [rva,target]:{std::pair<unsigned,void*>{0xaa910,(void*)web_init},{0x49720,(void*)allocate_record},{0x359e0,(void*)prepare_event},{0x35b80,(void*)prepare_event},{0x49740,(void*)release_record}})
  boundaries.push_back({"registration_boundary_"+std::to_string(rva),rva,{base+rva,base+rva+6},rf::HookKind::inline_hook,target,rva==0xaa910?&nativeWebInitialize:nullptr});
 hooks.install("offline_registration",boundaries);
 auto initialize=(long(__thiscall*)(void*,std::uintptr_t))(base+0x389a0);
 for(auto c:cases){
  alignas(4) unsigned char manager[0x50]{},lobbies[2][0x200]{};
  auto critical=reinterpret_cast<CRITICAL_SECTION*>(manager+0x14);InitializeCriticalSection(critical);
  auto sentinel=reinterpret_cast<std::uintptr_t*>(manager+0x30);sentinel[0]=sentinel[1]=(std::uintptr_t)sentinel;
  allocationCount=webCalls=eventCalls=freeCount=0;memset(recordPool,0,sizeof(recordPool));
  for(auto& lobby:lobbies){
   *reinterpret_cast<void**>(lobby+0x24)=manager;
   check(initialize(lobby,c.handle)==0,"original Initialize accepts duplicate handle");
   check(*reinterpret_cast<std::uintptr_t*>(lobby+0x28)==c.handle,"native stored handle");
  }
  check(allocationCount==2&&webCalls==2&&eventCalls==4,"two registrations completed");
  check(recordPool[0][2]==c.handle&&recordPool[1][2]==c.handle,"two native inserted duplicate records");
  check(recordPool[0][3]==(std::uintptr_t)lobbies[0]&&recordPool[1][3]==(std::uintptr_t)lobbies[1],"distinct registered objects");
  check(find(manager,c.handle)==recordPool[0]+2,"native registrations resolve older object");
  check(sentinel[0]==(std::uintptr_t)recordPool[1]&&sentinel[1]==(std::uintptr_t)recordPool[0],"native list insertion order");
  // This is the same handle-only unregister operation used by the native destructor.
  auto remove=(void(__thiscall*)(void*,std::uintptr_t))(base+0x4bca0);
  remove(manager,*reinterpret_cast<std::uintptr_t*>(lobbies[1]+0x28));
  check(freeCount==1&&freedRecords[0]==recordPool[0],"newer object's handle unregisters older record");
  check(find(manager,c.handle)==recordPool[1]+2,"newer record remains after first removal");
  remove(manager,c.handle);
  check(freeCount==2&&freedRecords[1]==recordPool[1]&&find(manager,c.handle)==nullptr,"second removal empties registration list");
  check(sentinel[0]==(std::uintptr_t)sentinel&&sentinel[1]==(std::uintptr_t)sentinel,"native unlink restores empty list");
  DeleteCriticalSection(critical);
 }
 hooks.install("producer_retry",rf::multiplayer_handle_uniqueness::producer_hooks_at((std::uintptr_t)base));
 hooks.install("uniqueness",rf::multiplayer_handle_uniqueness::hooks_at((std::uintptr_t)base));
 for(auto c:cases){
  alignas(4) unsigned char manager[0x50]{},lobbies[3][0x200]{};
  auto critical=reinterpret_cast<CRITICAL_SECTION*>(manager+0x14);InitializeCriticalSection(critical);
  auto sentinel=reinterpret_cast<std::uintptr_t*>(manager+0x30);sentinel[0]=sentinel[1]=(std::uintptr_t)sentinel;
  allocationCount=webCalls=eventCalls=freeCount=0;memset(recordPool,0,sizeof(recordPool));
  for(auto& lobby:lobbies)*reinterpret_cast<void**>(lobby+0x24)=manager;
  check(initialize(lobbies[0],c.handle)==0,"guard permits unique handle");
  check((unsigned)initialize(lobbies[1],c.handle)==rf::multiplayer_handle_uniqueness::duplicate_status,"guard rejects duplicate explicitly");
  check(allocationCount==1&&eventCalls==2&&webCalls==2,"rejection before allocation and event preparation");
  check(*reinterpret_cast<std::uintptr_t*>(lobbies[1]+0x28)==0&&find(manager,c.handle)==recordPool[0]+2,"rejected object owns no handle and prior owner remains");
  bool unlocked=false;std::thread probe([&]{unlocked=TryEnterCriticalSection(critical)!=0;if(unlocked)LeaveCriticalSection(critical);});probe.join();check(unlocked,"duplicate path releases native lock");
  check(initialize(lobbies[2],c.handle^0x20)==0,"new value succeeds after rejection");
  auto remove=(void(__thiscall*)(void*,std::uintptr_t))(base+0x4bca0);remove(manager,c.handle);remove(manager,c.handle^0x20);
  check(freeCount==2&&sentinel[0]==(std::uintptr_t)sentinel,"guarded records cleanly removed");DeleteCriticalSection(critical);
 }
 unsigned concurrentCases=0;
 for(bool duplicate:{false,true})for(unsigned repeat=0;repeat<8;++repeat){
  alignas(4) unsigned char manager[0x50]{},lobbies[2][0x200]{};
  auto critical=reinterpret_cast<CRITICAL_SECTION*>(manager+0x14);InitializeCriticalSection(critical);
  auto sentinel=reinterpret_cast<std::uintptr_t*>(manager+0x30);sentinel[0]=sentinel[1]=(std::uintptr_t)sentinel;
  allocationCount=webCalls=eventCalls=freeCount=0;memset(recordPool,0,sizeof(recordPool));
  for(auto& lobby:lobbies)*reinterpret_cast<void**>(lobby+0x24)=manager;
  const std::uintptr_t handles[]={cases[0].handle,duplicate?cases[0].handle:cases[0].handle^0x20};
  long results[2]{};std::exception_ptr exceptions[2];std::barrier barrier(2);entryBarrier=&barrier;
  auto run=[&](unsigned i){try{results[i]=initialize(lobbies[i],handles[i]);}catch(...){exceptions[i]=std::current_exception();}};
  std::thread first(run,0),second(run,1);first.join();second.join();entryBarrier=nullptr;
  for(auto e:exceptions)if(e)std::rethrow_exception(e);
  unsigned winners=0;
  for(unsigned i=0;i<2;++i){
   if(results[i]==0){++winners;auto entry=find(manager,handles[i]);check(entry&&entry[1]==(std::uintptr_t)lobbies[i],"winner owns its native registry entry");}
   else check(duplicate&&(unsigned)results[i]==rf::multiplayer_handle_uniqueness::duplicate_status&&*reinterpret_cast<std::uintptr_t*>(lobbies[i]+0x28)==0,"only duplicate contender rejected without ownership");
  }
  check(winners==(duplicate?1u:2u)&&allocationCount==winners&&webCalls==2&&eventCalls==2*winners,"exact contender outcomes");
  auto remove=(void(__thiscall*)(void*,std::uintptr_t))(base+0x4bca0);
  for(unsigned i=0;i<2;++i)if(results[i]==0)remove(manager,handles[i]);
  check(freeCount==winners&&sentinel[0]==(std::uintptr_t)sentinel&&sentinel[1]==(std::uintptr_t)sentinel,"concurrent registry cleanup");
  DeleteCriticalSection(critical);++concurrentCases;
 }
 std::cout<<"PASS "<<concurrentCases<<" barrier-synchronized two-thread native registration cases\n";
 sdkBase=base;std::vector<rf::HookRequest> httpBoundaries;
 for(auto [rva,target]:{std::pair<unsigned,void*>{0x81170,(void*)cleanup_wait},{0xaaa20,(void*)allocate_web},{0xaaa40,(void*)release_web},{0xe65d0,(void*)trace_level},{0xe6a40,(void*)trace_callback},{0xe6ae0,(void*)http_initialize},{0xe7ce0,(void*)retry_allowed},{0xe7ed0,(void*)request_timeout},{0xe4b00,(void*)queue_create},{0xe4a80,(void*)queue_close},{0xe6350,(void*)async_status},{0xe6a90,(void*)http_cleanup},{0xe5660,(void*)queue_terminate}})
  httpBoundaries.push_back({"http_boundary_"+std::to_string(rva),rva,{base+rva,base+rva+6},rf::HookKind::inline_hook,target});
 hooks.install("http_boundaries",httpBoundaries);
 std::vector<rf::HookRequest> producerBoundaries;
 for(auto [rva,target]:{std::pair<unsigned,void*>{0x29de0,(void*)generation_boundary},{0x2be80,(void*)destroy_node},{0x3d8c0,(void*)queue3},{0x3e180,(void*)queue3},{0x3eb80,(void*)queue4},{0x3d3b0,(void*)queue4},{0x3fc60,(void*)queue4}})
  producerBoundaries.push_back({"producer_boundary_"+std::to_string(rva),rva,{base+rva,base+rva+6},rf::HookKind::inline_hook,target,rva==0x2be80?&nativeDestructor:nullptr});
 hooks.install("producer_boundaries",producerBoundaries);
 const unsigned producers[]{0x3df30,0x3e930,0x3f4b0,0x400f0,0x40350};unsigned producerCases=0;
 for(webMode=0;webMode<13;++webMode)for(unsigned kind=0;kind<5;++kind)for(scenario=0;scenario<(webMode>=3&&webMode<10?1u:3u);++scenario){
  const bool initializationFails=webMode>=3&&webMode<10;const bool succeeds=!initializationFails&&scenario==0;
  alignas(4) unsigned char stateManager[0x50]{},manager[0x80]{},oldLobby[0x200]{};
  auto stateLock=reinterpret_cast<CRITICAL_SECTION*>(stateManager+0x14);auto managerLock=reinterpret_cast<CRITICAL_SECTION*>(manager+0x1c);
  InitializeCriticalSection(stateLock);InitializeCriticalSection(managerLock);
  auto stateHead=reinterpret_cast<std::uintptr_t*>(stateManager+0x30);stateHead[0]=stateHead[1]=(std::uintptr_t)stateHead;
  auto pendingHead=reinterpret_cast<std::uintptr_t*>(manager+0x38);pendingHead[0]=pendingHead[1]=(std::uintptr_t)pendingHead;
  *reinterpret_cast<void**>(manager+0x10)=stateManager;*reinterpret_cast<void**>(oldLobby+0x24)=stateManager;
  allocationCount=webCalls=eventCalls=freeCount=0;memset(recordPool,0,sizeof(recordPool));
  nodeCount=nodeDestructs=nodeFrees=generationCalls=queueCalls=0;oldHandle=cases[0].handle;newHandle=oldHandle^0x20;
  check(initialize(oldLobby,oldHandle)==0,"seed old live registration");
  unsigned data[8]{};expectedA=data;expectedB=data+2;expectedC=data+4;expectedContext=data+6;std::uintptr_t output=0xdeadbeef;
  realWeb=true;cleanupCalls=closeCalls=deferredCallbacks=0;
  long result=kind<2?((long(__thiscall*)(void*,void*,void*,void*,std::uintptr_t*))(base+producers[kind]))(manager,expectedA,expectedB,expectedContext,&output):((long(__thiscall*)(void*,void*,void*,void*,void*,std::uintptr_t*))(base+producers[kind]))(manager,expectedA,expectedB,expectedC,expectedContext,&output);
  check(result==(webMode>=8&&webMode<10?static_cast<long>(0x8007000eu):initializationFails?initializationFailure:succeeds?0:static_cast<long>(0x800700b7u)),"producer result");
  check(output==(succeeds?newHandle:0xdeadbeefu),"native output coherent or untouched on failure");
  auto expectedAttempts=initializationFails?1u:scenario==0?2u:scenario==1?1u:64u;
  check(generationCalls==expectedAttempts&&nodeCount==expectedAttempts&&nodeDestructs==expectedAttempts-(succeeds?1:0)&&nodeFrees==nodeDestructs,"native failed local cleanup count");
  check(queueCalls==(initializationFails||scenario==2?0u:1u),"collision never queues operation");
  check(find(stateManager,oldHandle)[1]==(std::uintptr_t)oldLobby,"prior lobby remains registered");
  if(initializationFails)check(allocationCount==1&&eventCalls==2,"initialization failure never reaches registration or event preparation");
  auto remove=(void(__thiscall*)(void*,std::uintptr_t))(base+0x4bca0);
  if(succeeds){check(find(stateManager,newHandle)[1]==(std::uintptr_t)(nodePool[1]+8)&&pendingHead[0]==(std::uintptr_t)nodePool[1]&&pendingHead[1]==pendingHead[0],"original manager publishes only successful new node");pendingHead[0]=pendingHead[1]=(std::uintptr_t)pendingHead;*reinterpret_cast<std::uintptr_t*>(nodePool[1])=0;*reinterpret_cast<std::uintptr_t*>(nodePool[1]+4)=0;destroy_node(nodePool[1]+8,nullptr);release_node(nodePool[1]);}
  else check(pendingHead[0]==(std::uintptr_t)pendingHead&&pendingHead[1]==pendingHead[0],"failed producer publishes no node");
  check(nodeDestructs==nodeCount&&nodeFrees==nodeCount,"all actual native objects destroyed before fixture exit");
  check(!webOutstanding&&!cacheOutstanding&&!treeOutstanding&&!queueOutstanding&&cleanupCalls==(webMode==8?0u:nodeCount)&&closeCalls==(initializationFails?0u:nodeCount),"all native web/cache/queue resources balanced");
  check(!callbackWorker.joinable()&&deferredCallbacks==(webMode>=10?nodeCount*(webMode==12?2u:1u):0u),"all deferred native callbacks complete before release");
  check(*reinterpret_cast<unsigned*>(base+0x335ed8)==0&&*reinterpret_cast<void**>(base+0x335edc)==nullptr,"native retry cache ownership reset");realWeb=false;remove(stateManager,oldHandle);DeleteCriticalSection(managerLock);DeleteCriticalSection(stateLock);++producerCases;
 }
 hooks.remove("producer_boundaries");hooks.remove("http_boundaries");std::cout<<"PASS "<<producerCases<<" original producer and allocated web lifetime cases; HTTP/task-queue APIs, events, operation and allocator controlled\n";
 hooks.remove("uniqueness");hooks.remove("producer_retry");
 std::cout<<"PASS three guarded unique/duplicate/retry cases and cross-thread lock-release checks\n";
 hooks.remove("offline_registration");check(hooks.count()==0,"all hooks removed");
 std::cout<<"PASS three original Initialize duplicate-registration and handle-only removal cases; web/event preparation and allocator controlled\n";
 std::cout<<"PASS "<<calls<<" original generator calls, three exact recurrences; fixed seeds, no SDK lobby or network\n";
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
