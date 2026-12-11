#include "fixes/multiplayer_callback_lifetime/module.hpp"
#include "fixes/multiplayer_event_batch/module.hpp"
#include "fixes/multiplayer_search_recovery/module.hpp"
#include <windows.h>
#include <string>
#include <unordered_map>
#include <vector>
#include <iostream>
#include <stdexcept>
#include <new>
using Map=std::unordered_map<std::string,std::string>;
using WMap=std::unordered_map<std::wstring,std::wstring>;
struct RawDto { alignas(4) unsigned char bytes[0xd0]; };
using Vec=std::vector<RawDto>;
struct Search { const char* id;const char* connection;void* owner;unsigned max,count,property_count;const char** keys;const char** values;unsigned friend_count;void* friends;unsigned lock; };
void check(bool v,const char* m){if(!v)throw std::runtime_error(m);}
void* originalUpdate{};void* nativeTidy{};
unsigned char* base;
unsigned notifications,errors;long received;bool throwCallback;
struct NativeString{unsigned words[6];};
void __fastcall notify(void*,void*,long* status){++notifications;received=*status;if(throwCallback)throw 73;}
void __fastcall error(void*,void*,const NativeString* s){
 ++errors;auto text=s->words[5]<8?reinterpret_cast<const wchar_t*>(s):reinterpret_cast<const wchar_t*>(s->words[0]);
 check(s->words[4]>0 && text,"native error text");if(throwCallback)throw 73;
}
unsigned expectedSize;
void __fastcall success(void*,void*,const Vec* value){
 ++notifications;check(value->size()==expectedSize,"native success size");
 check(reinterpret_cast<const WMap*>(value->front().bytes+0x68)->at(L"mod_name")== (expectedSize==2?L"game-mod":L"chat-mod"),"native success contents");
 if(throwCallback)throw 73;
}

void* eventBatch[1];unsigned starts,finishes,contextFrees,nodeFrees,callbackDestroys;void* expectedContext{};void* expectedNode{};void* realDelete{};
long __stdcall start_events(void*,unsigned* count,void*** events){++starts;*count=1;*events=eventBatch;return 0;}
long __stdcall finish_events(void*,unsigned count,void** events){check(count==1&&events[0]==eventBatch[0],"finish owned event");++finishes;return 0;}
int __cdecl mutex_stub(void*){return 0;}
unsigned __cdecl hash_stub(void*){return 0;}
void* __fastcall lookup_stub(void*,void*,unsigned* out,void*,unsigned){out[0]=out[1]=0;return out;}
void __fastcall tick_stub(void*,void*){}
void __cdecl observed_delete(void* p,unsigned size){
 if(p==expectedContext){check(size==0x38&&*reinterpret_cast<void**>(static_cast<unsigned char*>(p)+0x24)==nullptr,"context destroyed before delete");++contextFrees;expectedContext=nullptr;}
 if(p==expectedNode){check(size==12,"node size");++nodeFrees;expectedNode=nullptr;}
 reinterpret_cast<void(__cdecl*)(void*,unsigned)>(realDelete)(p,size);
}
struct Forward{void** table;unsigned* closure;};
void __fastcall forward(Forward* self,void*,void** event,long* status){reinterpret_cast<void(__thiscall*)(void*,void**,long*)>(base+0x38680)(self->closure,event,status);}
void __fastcall destroy_forward(void*,void*,bool heap){check(heap,"external callback holder");++callbackDestroys;}
struct IatPatch{void** slot;void* original;
 IatPatch(unsigned rva,void* target):slot(reinterpret_cast<void**>(base+rva)),original(*slot){set(target);}
 void set(void* value){DWORD old{},ignored{};check(VirtualProtect(slot,4,PAGE_READWRITE,&old)!=0,"iat protect");*slot=value;check(VirtualProtect(slot,4,old,&ignored)!=0,"iat restore protection");}
 ~IatPatch(){set(original);}
};
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 auto identity=rf::inspect_binary(path);check(rf::multiplayer_search_recovery::supported(identity),"identity");
 IatPatch start(0x981b8,reinterpret_cast<void*>(start_events)),finish(0x981b0,reinterpret_cast<void*>(finish_events)),hash(0x98234,reinterpret_cast<void*>(hash_stub)),lock(0x98058,reinterpret_cast<void*>(mutex_stub)),unlock(0x98054,reinterpret_cast<void*>(mutex_stub));
 rf::HookManager hooks(base,identity.image_size);
 std::vector<rf::HookRequest> boundaries;
 for(auto [rva,target]:{std::pair<unsigned,void*>{0x38b00,reinterpret_cast<void*>(lookup_stub)},{0x39170,reinterpret_cast<void*>(tick_stub)},{0x37880,reinterpret_cast<void*>(tick_stub)},{0x35f90,reinterpret_cast<void*>(tick_stub)}})
  boundaries.push_back({"offline_"+std::to_string(rva),rva,{base+rva,base+rva+6},rf::HookKind::inline_hook,target});
 boundaries.push_back({"delete_observer",0x864c6,{0x55,0x8b,0xec,0xff,0x75,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(observed_delete),&realDelete});hooks.install("boundaries",boundaries);
 auto recovery=rf::multiplayer_search_recovery::hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.install("recovery",recovery);
 auto lifetime=rf::multiplayer_callback_lifetime::hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.install("lifetime",lifetime);
 auto batch=rf::multiplayer_event_batch::hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.install("batch",batch);
 unsigned eventType=99;for(unsigned i=0;i<16;++i)if(*reinterpret_cast<void**>(base+0x31ec8+4*i)==base+0x31b5c)eventType=i;check(eventType<16,"native find event table");
 auto ctor=reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830);auto dtor=reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20);
 auto allocate=reinterpret_cast<void*(__cdecl*)(unsigned)>(base+0x86496);auto update=reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(base+0xe1d0);nativeTidy=base+0x109b0;
 unsigned cases=0;
 for(bool heap:{false,true})for(bool malformed:{false,true})for(bool throwing:{false,true}){
  alignas(4) unsigned char service[0x900]{};auto storage=service+0x2c8;auto manager=storage+0x88;auto dispatcher=storage+0x30;
  auto games=new(manager)Vec;auto chats=new(manager+12)Vec;auto game=manager+0x18;auto chat=manager+0x184;ctor(game);ctor(chat);
  std::string ids[2]={heap?std::string(45,'g'):"game",heap?std::string(45,'c'):"chat"};
  for(unsigned i=0;i<2;++i){auto lobby=i?chat:game;*reinterpret_cast<std::string*>(lobby+0x11c)=ids[i];(*reinterpret_cast<Map*>(lobby+0xd4))["mod_desc"]="valid";(*reinterpret_cast<Map*>(lobby+0xf4))["mod_name"]=i?"chat-mod":"game-mod";lobby[0xd0]=1;}
  Search inputs[2]{};inputs[0].id=ids[0].c_str();inputs[1].id=ids[1].c_str();update(manager,inputs+1,1,false);unsigned char old[12];memcpy(old,games,12);
  unsigned closure[16]{},event[8]{};alignas(4) unsigned char consumer[0x78]{};*reinterpret_cast<void**>(consumer)=base+0x9b2a0;*reinterpret_cast<void**>(consumer+8)=service;
  void* errorTable[]={nullptr,nullptr,reinterpret_cast<void*>(error)};void** errorObject=errorTable;*reinterpret_cast<void**>(consumer+0x5c)=&errorObject;
  void* successTable[]={nullptr,nullptr,reinterpret_cast<void*>(success)};void** successObject=successTable;*reinterpret_cast<void**>(consumer+0x34)=&successObject;
  closure[2]=reinterpret_cast<unsigned>(storage);closure[13]=reinterpret_cast<unsigned>(consumer);closure[14]=3;
  event[0]=eventType;event[5]=2;event[6]=reinterpret_cast<unsigned>(inputs);eventBatch[0]=event;
  void* forwardTable[]={nullptr,nullptr,reinterpret_cast<void*>(forward),nullptr,reinterpret_cast<void*>(destroy_forward)};Forward receiver{forwardTable,closure};
  starts=finishes=contextFrees=nodeFrees=callbackDestroys=0;
  for(unsigned attempt=0;attempt<2;++attempt){
   bool bad=malformed&&attempt==0;(*reinterpret_cast<Map*>(chat+0xd4))["mod_desc"]=bad?std::string(1,static_cast<char>(-1)):"valid";chat[0xd0]=1;
   auto context=static_cast<unsigned char*>(allocate(0x38));memset(context,0,0x38);*reinterpret_cast<void**>(context+0x24)=&receiver;context[0x28]=3;expectedContext=context;
   auto node=static_cast<unsigned*>(allocate(12));expectedNode=node;unsigned sentinel[3]{};sentinel[0]=sentinel[1]=reinterpret_cast<unsigned>(node);node[0]=node[1]=reinterpret_cast<unsigned>(sentinel);node[2]=reinterpret_cast<unsigned>(context);
   *reinterpret_cast<unsigned*>(dispatcher+0x30)=reinterpret_cast<unsigned>(sentinel);*reinterpret_cast<unsigned*>(dispatcher+0x34)=1;event[4]=reinterpret_cast<unsigned>(context);
   notifications=errors=0;expectedSize=2;throwCallback=throwing&&attempt==0;int caught=0;
   try{reinterpret_cast<void(__thiscall*)(void*)>(base+0x31500)(storage);}catch(int n){caught=n;}
   check(caught==(throwCallback?73:0),"original update exception propagation");
   check(errors==unsigned(bad)&&notifications==unsigned(!bad),"one selected terminal callback");
   check(starts==attempt+1&&finishes==attempt+1&&contextFrees==attempt+1&&nodeFrees==attempt+1&&callbackDestroys==attempt+1,"context/node/batch released exactly once");
   check(*reinterpret_cast<unsigned*>(dispatcher+0x34)==0&&sentinel[0]==reinterpret_cast<unsigned>(sentinel)&&sentinel[1]==sentinel[0],"native pop emptied queue");
   if(bad)check(!memcmp(old,games,12),"failed search retains old vector");else check(games->size()==2,"successful search commits");
  }
  reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(games);reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(chats);games->~Vec();chats->~Vec();dtor(game);dtor(chat);++cases;
 }
 hooks.remove("batch");hooks.remove("lifetime");hooks.remove("recovery");hooks.remove("boundaries");check(hooks.count()==0,"hooks removed");
 std::cout<<"PASS "<<cases<<" native Update/pop/recovery/cleanup cases plus successor events; offline SDK source\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
