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
struct Receiver{void** table;unsigned kind;};
unsigned clones,destructions,creates,joins,expectedType;std::wstring expectedId;
void* __fastcall clone(Receiver* source,void*,void* destination){++clones;return new(destination)Receiver(*source);}
void __fastcall destroy(Receiver*,void*,bool deallocate){check(!deallocate,"inline callback ownership");++destructions;}
void __fastcall invite_success(void*,void*,const RawDto* dto){
 ++notifications;check(reinterpret_cast<const WMap*>(dto->bytes+0x68)->at(L"mod_name")==L"game-mod","invitation selected first result");if(throwCallback)throw 73;
}
void __fastcall invite_error(void*,void*,const NativeString* s){
 ++errors;auto text=s->words[5]<8?reinterpret_cast<const wchar_t*>(s):reinterpret_cast<const wchar_t*>(s->words[0]);
 check(std::wstring(text,s->words[4])==L"Invalid lobby data.","direct chat decoding error");if(throwCallback)throw 73;
}
struct Function{unsigned words[10];};
void __cdecl create_impl(unsigned type,Function* success,Function* error){
 struct Cleanup {Function* value;~Cleanup(){reinterpret_cast<void(__thiscall*)(void*)>(base+0xa870)(value);}} successOwner{success},errorOwner{error};
 ++creates;check(type==expectedType,"chat type preserved");if(throwCallback)throw 73;
}
__declspec(naked) void create_boundary(){
 // Pass the original stack holders: compiler /GS parameter copies invalidate inline self pointers.
 __asm { push ebp
 mov ebp,esp
 lea eax,[ebp+34h]
 push eax
 lea eax,[ebp+0ch]
 push eax
 push dword ptr [ebp+8]
 call create_impl
 add esp,0ch
 mov esp,ebp
 pop ebp
 ret 54h }
}
void __cdecl join_impl(const std::wstring* id,Function* completion,unsigned chat){
 struct Cleanup{Function* value;~Cleanup(){reinterpret_cast<void(__thiscall*)(void*)>(base+0xa870)(value);}} owner{completion};
 ++joins;check(chat==1&&*id==expectedId,"selected chat ID and flag");if(throwCallback)throw 73;
}
__declspec(naked) void join_boundary(){
 __asm { push ebp
 mov ebp,esp
 push dword ptr [ebp+3ch]
 lea eax,[ebp+14h]
 push eax
 push dword ptr [ebp+0ch]
 call join_impl
 add esp,0ch
 mov esp,ebp
 pop ebp
 ret 38h }
}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 auto identity=rf::inspect_binary(path);check(rf::multiplayer_search_recovery::supported(identity),"identity");
 rf::HookManager hooks(base,identity.image_size);auto requests=rf::multiplayer_search_recovery::hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.install("recovery",requests);
 hooks.install("offline_boundaries",std::vector<rf::HookRequest>{
 {"create",0x1bca0,{0x55,0x8b,0xec,0x6a,0xff},rf::HookKind::inline_hook,reinterpret_cast<void*>(create_boundary)},
 {"join",0x32c10,{0x55,0x8b,0xec,0x6a,0xff},rf::HookKind::inline_hook,reinterpret_cast<void*>(join_boundary)}});
 auto ctor=reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830);auto dtor=reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20);
 auto getDto=reinterpret_cast<void*(__thiscall*)(void*)>(base+0x4050);
 nativeTidy=base+0x109b0;unsigned cases=0;
 using Blacklist=std::unordered_map<std::wstring,int>;static_assert(sizeof(Blacklist)==32);
 for(unsigned type:{1u,2u})for(bool heap:{false,true})for(unsigned blocked=0;blocked<4;++blocked)for(unsigned eligible=0;eligible<4;++eligible)for(bool throwing:{false,true}){
  alignas(8) unsigned char service[0x900]{};auto storage=service+0x2c8;auto manager=storage+0x88;
  auto games=new(manager)Vec;auto chats=new(manager+12)Vec;auto game=manager+0x18;auto chat=manager+0x184;ctor(game);ctor(chat);
  auto blacklist=new(service+0x8dc)Blacklist;
  for(unsigned offset:{0x7c4u,0x7dcu,0x814u,0x82cu})new(service+offset)std::string("fixture");
  std::string ids[2]={heap?std::string(45,'g'):"game",heap?std::string(45,'c'):"chat"};
  Search inputs[2]{};int selected=-1;
  for(unsigned i=0;i<2;++i){
   auto lobby=i?chat:game;*reinterpret_cast<std::string*>(lobby+0x11c)=ids[i];lobby[0xd0]=1;getDto(lobby);
   // Explicitly exercise the audited signed-positive DTO field used by native selection.
   *reinterpret_cast<int*>(lobby+0x4c)=(eligible&(1u<<i))?1:0;
   std::wstring id(ids[i].begin(),ids[i].end());(*blacklist)[id]=(blocked&(1u<<i))?3:2;
   if(selected<0&&!(blocked&(1u<<i))&&(eligible&(1u<<i))){selected=static_cast<int>(i);expectedId=id;}
   inputs[i].id=ids[i].c_str();
  }
  unsigned closure[16]{},event[8]{};alignas(4) unsigned char consumer[0x80]{};
  *reinterpret_cast<void**>(consumer)=base+0x9b55c;*reinterpret_cast<void**>(consumer+8)=service;*reinterpret_cast<unsigned*>(consumer+12)=type;expectedType=type;
  void* errorTable[]={reinterpret_cast<void*>(clone),reinterpret_cast<void*>(clone),reinterpret_cast<void*>(invite_error),nullptr,reinterpret_cast<void*>(destroy)};Receiver errorObject{errorTable,1};*reinterpret_cast<void**>(consumer+0x5c)=&errorObject;
  void* successTable[]={reinterpret_cast<void*>(clone),reinterpret_cast<void*>(clone),reinterpret_cast<void*>(invite_success),nullptr,reinterpret_cast<void*>(destroy)};Receiver successObject{successTable,0};*reinterpret_cast<void**>(consumer+0x34)=&successObject;
  closure[2]=reinterpret_cast<unsigned>(storage);closure[13]=reinterpret_cast<unsigned>(consumer);closure[14]=type;
  event[5]=2;event[6]=reinterpret_cast<unsigned>(inputs);void* eventPtr=event;long status=0;
  notifications=errors=clones=destructions=creates=joins=0;throwCallback=throwing;int caught=0;
  try{reinterpret_cast<void(__thiscall*)(void*,void**,long*)>(base+0x38680)(closure,&eventPtr,&status);}catch(int n){caught=n;}
  check(caught==(throwing?73:0),"boundary exception propagation");
  check(joins==unsigned(selected>=0)&&creates==unsigned(selected<0)&&notifications==0&&errors==0,"native join/create decision");
  check(clones==(selected>=0?6u:4u)&&destructions==clones,"callback copy/move lifetime");
  check(chats->size()==2&&games->empty(),"filtering only modifies native local copy");
  for(unsigned i=0;i<2;++i)check(*reinterpret_cast<const std::wstring*>(chats->at(i).bytes)==std::wstring(ids[i].begin(),ids[i].end()),"source list identity preserved");
  reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(games);reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(chats);games->~Vec();chats->~Vec();dtor(game);dtor(chat);blacklist->~Blacklist();
  for(unsigned offset:{0x7c4u,0x7dcu,0x814u,0x82cu})reinterpret_cast<std::string*>(service+offset)->~basic_string();
  ++cases;
 }
 hooks.remove("offline_boundaries");hooks.remove("recovery");check(hooks.count()==0,"hooks removed");
 std::cout<<"PASS "<<cases<<" native chat selection cases; original blacklist/selection/member capture, offline join/create boundaries\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
