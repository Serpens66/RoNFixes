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
unsigned clones,destructions,creates,expectedType;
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
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 auto identity=rf::inspect_binary(path);check(rf::multiplayer_search_recovery::supported(identity),"identity");
 rf::HookManager hooks(base,identity.image_size);auto requests=rf::multiplayer_search_recovery::hooks_at(reinterpret_cast<std::uintptr_t>(base));
 hooks.install("search_recovery",requests);check(hooks.count()==2,"both hooks installed");
 hooks.install("create_boundary",std::vector<rf::HookRequest>{{"offline_create_boundary",0x1bca0,{0x55,0x8b,0xec,0x6a,0xff},rf::HookKind::inline_hook,reinterpret_cast<void*>(create_boundary)}});
 originalUpdate=base+0xe1d0;nativeTidy=base+0x109b0;
 auto ctor=reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830);auto dtor=reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20);
 auto copyDto=reinterpret_cast<void*(__thiscall*)(void*,const void*)>(base+0xcfa0);auto destroyDto=reinterpret_cast<void(__thiscall*)(void*)>(base+0x4ad0);
 auto update=reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(originalUpdate);
 unsigned cases=0;
 for(unsigned chatType:{1u,2u})for(bool heap:{false,true})for(unsigned outcome=0;outcome<3;++outcome)for(bool throwing:{false,true}){
  std::cerr<<"CASE type="<<chatType<<" heap="<<heap<<" outcome="<<outcome<<" throw="<<throwing<<std::endl;
  alignas(4) unsigned char service[0x900]{};auto storage=service+0x2c8;auto manager=storage+0x88;
  auto games=new(manager)Vec;auto chats=new(manager+12)Vec;auto game=manager+0x18;auto chat=manager+0x184;ctor(game);ctor(chat);
  std::string ids[2]={heap?std::string(45,'g'):"game",heap?std::string(45,'c'):"chat"};
  for(unsigned i=0;i<2;++i){auto lobby=i?chat:game;*reinterpret_cast<std::string*>(lobby+0x11c)=ids[i];(*reinterpret_cast<Map*>(lobby+0xd4))["mod_desc"]="valid";(*reinterpret_cast<Map*>(lobby+0xf4))["mod_name"]=i?"chat-mod":"game-mod";lobby[0xd0]=1;}
  Search inputs[2]{};inputs[0].id=ids[0].c_str();inputs[1].id=ids[1].c_str();
  update(manager,inputs+1,1,true);unsigned char old[12];memcpy(old,chats,12);
  if(outcome==0){(*reinterpret_cast<Map*>(chat+0xd4))["mod_desc"]=std::string(1,static_cast<char>(-1));chat[0xd0]=1;}
  unsigned closure[16]{},event[8]{};alignas(4) unsigned char consumer[0x80]{};
  *reinterpret_cast<void**>(consumer)=base+0x9b55c;*reinterpret_cast<void**>(consumer+8)=service;
  *reinterpret_cast<unsigned*>(consumer+12)=chatType;expectedType=chatType;
  void* errorTable[]={reinterpret_cast<void*>(clone),nullptr,reinterpret_cast<void*>(invite_error),nullptr,reinterpret_cast<void*>(destroy)};Receiver errorObject{errorTable,1};*reinterpret_cast<void**>(consumer+0x5c)=&errorObject;
  void* successTable[]={reinterpret_cast<void*>(clone),nullptr,reinterpret_cast<void*>(invite_success),nullptr,reinterpret_cast<void*>(destroy)};Receiver successObject{successTable,0};*reinterpret_cast<void**>(consumer+0x34)=&successObject;
  closure[2]=reinterpret_cast<unsigned>(storage);closure[13]=reinterpret_cast<unsigned>(consumer);closure[14]=chatType;
  event[5]=outcome==1?0:2;event[6]=reinterpret_cast<unsigned>(inputs);void* eventPtr=event;long status=outcome==2?static_cast<long>(0x80004005u):0;
  notifications=errors=clones=destructions=creates=0;throwCallback=throwing;int caught=0;
  try{reinterpret_cast<void(__thiscall*)(void*,void**,long*)>(base+0x38680)(closure,&eventPtr,&status);}catch(int n){caught=n;}
  bool malformed=outcome==0;
  check(errors==unsigned(malformed)&&notifications==0&&creates==unsigned(!malformed),"decode error cannot create room");
  check(caught==(throwing?73:0),"receiver/boundary exception propagation");
  check(clones==(malformed?0u:4u)&&destructions==clones,"all callback copies released");
  check(*reinterpret_cast<void**>(consumer+0x5c)==&errorObject&&*reinterpret_cast<void**>(consumer+0x34)==&successObject,"borrowed chat callbacks unchanged");
  if(outcome!=1)check(!memcmp(old,chats,12),"old chat list retained");else check(chats->empty(),"empty chat search committed");
  check(games->empty(),"game search vector untouched");
  reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(games);reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(chats);games->~Vec();chats->~Vec();dtor(game);dtor(chat);++cases;
 }
 hooks.remove("create_boundary");hooks.remove("search_recovery");check(hooks.count()==0,"both hooks removed");
 std::cout<<"PASS "<<cases<<" installed chat search cases; native decision path, offline create boundary; no network session or game\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
