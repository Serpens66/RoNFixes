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
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);
 base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 auto identity=rf::inspect_binary(path);check(rf::multiplayer_search_recovery::supported(identity),"identity");
 rf::HookManager hooks(base,identity.image_size);auto requests=rf::multiplayer_search_recovery::hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.validate(requests);
 originalUpdate=base+0xe1d0;nativeTidy=base+0x109b0;
 auto ctor=reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830);auto dtor=reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20);
 auto update=reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(originalUpdate);
 unsigned cases=0;
 // Only terminal UI receivers are synthetic. The upper native consumer and thunk run intact.
 hooks.install("search_recovery",requests);check(hooks.count()==2,"dependency and recovery installed");
  for(unsigned proximity:{0u,4u})for(bool heap:{false,true})for(unsigned outcome=0;outcome<3;++outcome)for(bool throwing:{false,true}){
   alignas(4) unsigned char service[0x900]{};auto storage=service+0x2c8;auto manager=storage+0x88;
   auto games=new(manager)Vec;auto chats=new(manager+12)Vec;auto game=manager+0x18;auto chat=manager+0x184;ctor(game);ctor(chat);
   std::string ids[2]={heap?std::string(45,'g'):"game",heap?std::string(45,'c'):"chat"};
   for(unsigned i=0;i<2;++i){auto lobby=i?chat:game;*reinterpret_cast<std::string*>(lobby+0x11c)=ids[i];(*reinterpret_cast<Map*>(lobby+0xd4))["mod_desc"]="valid";(*reinterpret_cast<Map*>(lobby+0xf4))["mod_name"]=i?"chat-mod":"game-mod";lobby[0xd0]=1;}
   Search inputs[2]{};inputs[0].id=ids[0].c_str();inputs[1].id=ids[1].c_str();
   update(manager,inputs+1,1,false);unsigned char old[12];memcpy(old,games,12);
   if(outcome==0){(*reinterpret_cast<Map*>(chat+0xd4))["mod_desc"]=std::string(1,static_cast<char>(-1));chat[0xd0]=1;}
   unsigned closure[16]{},event[8]{};alignas(4) unsigned char consumer[0x78]{};
   *reinterpret_cast<void**>(consumer)=base+0x9b2a0;
   *reinterpret_cast<void**>(consumer+8)=service;*reinterpret_cast<unsigned*>(consumer+12)=proximity;
   void* errorTable[]={nullptr,nullptr,reinterpret_cast<void*>(error)};void** errorObject=errorTable;*reinterpret_cast<void**>(consumer+0x5c)=&errorObject;
   void* successTable[]={nullptr,nullptr,reinterpret_cast<void*>(success)};void** successObject=successTable;*reinterpret_cast<void**>(consumer+0x34)=&successObject;
   closure[2]=reinterpret_cast<unsigned>(storage);closure[13]=reinterpret_cast<unsigned>(consumer);closure[14]=3;
   event[5]=2;event[6]=reinterpret_cast<unsigned>(inputs);void* eventPtr=event;long status=outcome==2?static_cast<long>(0x80004005u):0;
   notifications=errors=0;throwCallback=throwing;expectedSize=outcome==1?2:1;int caught=0;
   try{reinterpret_cast<void(__thiscall*)(void*,void**,long*)>(base+0x38680)(closure,&eventPtr,&status);}catch(int n){caught=n;}
   bool failed=outcome!=1;bool reachesSuccess=!failed;
   check(errors==unsigned(failed)&&notifications==unsigned(reachesSuccess),"actual native terminal counts");
   check(caught==(throwing?73:0),"callback exception propagation");
   if(failed)check(!memcmp(old,games,12)&&reinterpret_cast<WMap*>(games->front().bytes+0x68)->at(L"mod_name")==L"chat-mod","old list retained");
   else check(games->size()==2,"new list committed");
   reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(games);reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(chats);games->~Vec();chats->~Vec();dtor(game);dtor(chat);++cases;
  }
 hooks.remove("search_recovery");check(hooks.count()==0,"both hooks removed");
 const unsigned char entry[]={0x55,0x8b,0xec,0x83,0xec,0x08};
 check(!memcmp(base+0x38680,entry,6),"completion entry restored");
 std::cout<<"PASS "<<cases<<" installed search-recovery hook cases; native consumer and mandatory failure exit; no network session or game\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
