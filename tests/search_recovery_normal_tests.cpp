#include "fixes/multiplayer_search_failure/module.hpp"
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
void __fastcall transactional_update(void* manager,void*,const Search* results,unsigned count,bool chat){
 auto selected=static_cast<unsigned char*>(manager)+(chat?12:0);
 // Transfer only the three vector pointers, retaining native ownership of DTOs.
 alignas(4) unsigned char previous[12];memcpy(previous,selected,12);memset(selected,0,12);
 auto tidy=reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy);
 try{reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(originalUpdate)(manager,results,count,chat);}
 catch(...){tidy(selected);memcpy(selected,previous,12);throw;}
 tidy(previous);
}

unsigned char* base;
unsigned notifications,errors;long received;bool throwCallback;
struct NativeString{unsigned words[6];};
void __fastcall notify(void*,void*,long* status){++notifications;received=*status;if(throwCallback)throw 73;}
void __fastcall error(void*,void*,const NativeString* s){
 ++errors;auto text=s->words[5]<8?reinterpret_cast<const wchar_t*>(s):reinterpret_cast<const wchar_t*>(s->words[0]);
 check(s->words[4]>0 && text,"native error text");if(throwCallback)throw 73;
}
void status_call(void* impl,long status){auto table=*reinterpret_cast<void***>(impl);reinterpret_cast<void(__thiscall*)(void*,long*)>(table[2])(impl,&status);}
bool failure(void* impl,long status){
 if(!impl)return false;auto table=*reinterpret_cast<void**>(impl);
 if(table==base+0x9b2a0||table==base+0x9b3f0){status_call(impl,status);return true;}
 if(table!=base+0x9b55c)return false;
 NativeString text{};const wchar_t* message=L"Invalid lobby data.";
 reinterpret_cast<void*(__thiscall*)(void*,const wchar_t*,unsigned)>(base+0x8980)(&text,message,static_cast<unsigned>(std::char_traits<wchar_t>::length(message)));
 reinterpret_cast<void(__thiscall*)(void*,NativeString)>(base+0x20d70)(static_cast<unsigned char*>(impl)+0x38,text);
 return true;
}
void complete(unsigned* closure,void** event,long* status){
 if(*status<0){reinterpret_cast<void(__thiscall*)(void*,void**,long*)>(base+0x38680)(closure,event,status);return;}
 auto data=static_cast<unsigned*>(*event);auto impl=reinterpret_cast<void*>(closure[13]);
 try{transactional_update(reinterpret_cast<unsigned char*>(closure[2])+0x88,nullptr,reinterpret_cast<const Search*>(data[6]),data[5],closure[14]!=3);}
 catch(const std::range_error&){if(failure(impl,static_cast<long>(0x8007000du)))return;throw;}
 catch(const std::bad_alloc&){if(failure(impl,static_cast<long>(0x8007000eu)))return;throw;}
 // Callback exceptions must not enter the update-error catch or roll back a valid refresh.
 status_call(impl,static_cast<long>(data[1]));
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
 auto identity=rf::inspect_binary(path);check(rf::multiplayer_search_failure::supported(identity),"identity");
 rf::HookManager hooks(base,identity.image_size);auto requests=rf::multiplayer_search_failure::hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.validate(requests);
 originalUpdate=base+0xe1d0;nativeTidy=base+0x109b0;
 auto ctor=reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830);auto dtor=reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20);
 auto update=reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(originalUpdate);
 unsigned cases=0;
 // Only terminal UI receivers are synthetic. The upper native consumer and thunk run intact.
 for(unsigned phase=0;phase<3;++phase){
  if(phase==1)hooks.install("search_failure",requests);
  if(phase==2)hooks.remove("search_failure");
  check(hooks.count()==(phase==1?1u:0u),"hook count");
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
   try{complete(closure,&eventPtr,&status);}catch(int n){caught=n;}
   bool failed=outcome!=1;bool reachesSuccess=!failed||(!throwing&&phase!=1);
   check(errors==unsigned(failed)&&notifications==unsigned(reachesSuccess),"actual native terminal counts");
   check(caught==(throwing?73:0),"callback exception propagation");
   if(failed)check(!memcmp(old,games,12)&&reinterpret_cast<WMap*>(games->front().bytes+0x68)->at(L"mod_name")==L"chat-mod","old list retained");
   else check(games->size()==2,"new list committed");
   reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(games);reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(chats);games->~Vec();chats->~Vec();dtor(game);dtor(chat);++cases;
  }
 }
 std::cout<<"PASS "<<cases<<" actual normal-search consumer cases; original/fixed/restored failure exit; no network session or game\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
