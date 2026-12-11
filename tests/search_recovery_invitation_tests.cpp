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


struct Receiver{void** table;unsigned kind;};
unsigned clones,destructions;std::wstring invitation;
void* __fastcall clone(Receiver* source,void*,void* destination){++clones;return new(destination)Receiver(*source);}
void __fastcall destroy(Receiver*,void*,bool deallocate){check(!deallocate,"inline callback ownership");++destructions;}
void __fastcall invite_success(void*,void*,const RawDto* dto){
 ++notifications;check(reinterpret_cast<const WMap*>(dto->bytes+0x68)->at(L"mod_name")==L"game-mod","invitation selected first result");if(throwCallback)throw 73;
}
void __fastcall invite_error(void*,void*,const NativeString* s){
 ++errors;auto text=s->words[5]<8?reinterpret_cast<const wchar_t*>(s):reinterpret_cast<const wchar_t*>(s->words[0]);
 check(s->words[4]>0&&std::wstring(text,s->words[4]).find(invitation)!=std::wstring::npos,"native invitation error text");if(throwCallback)throw 73;
}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 check(rf::multiplayer_search_failure::supported(rf::inspect_binary(path)),"identity");
 originalUpdate=base+0xe1d0;nativeTidy=base+0x109b0;
 auto ctor=reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830);auto dtor=reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20);
 auto copyDto=reinterpret_cast<void*(__thiscall*)(void*,const void*)>(base+0xcfa0);auto destroyDto=reinterpret_cast<void(__thiscall*)(void*)>(base+0x4ad0);
 auto update=reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(originalUpdate);
 unsigned cases=0;
 for(unsigned width:{0u,7u,40u})for(bool heap:{false,true})for(unsigned outcome=0;outcome<4;++outcome)for(bool throwing:{false,true}){
  alignas(4) unsigned char service[0x900]{};auto storage=service+0x2c8;auto manager=storage+0x88;
  auto games=new(manager)Vec;auto chats=new(manager+12)Vec;auto game=manager+0x18;auto chat=manager+0x184;ctor(game);ctor(chat);
  std::string ids[2]={heap?std::string(45,'g'):"game",heap?std::string(45,'c'):"chat"};
  for(unsigned i=0;i<2;++i){auto lobby=i?chat:game;*reinterpret_cast<std::string*>(lobby+0x11c)=ids[i];(*reinterpret_cast<Map*>(lobby+0xd4))["mod_desc"]="valid";(*reinterpret_cast<Map*>(lobby+0xf4))["mod_name"]=i?"chat-mod":"game-mod";lobby[0xd0]=1;}
  Search inputs[2]{};inputs[0].id=ids[0].c_str();inputs[1].id=ids[1].c_str();
  update(manager,inputs+1,1,false);unsigned char old[12];memcpy(old,games,12);copyDto(service+0x660,&games->front());
  if(outcome==0){(*reinterpret_cast<Map*>(chat+0xd4))["mod_desc"]=std::string(1,static_cast<char>(-1));chat[0xd0]=1;}
  unsigned closure[16]{},event[8]{};alignas(4) unsigned char consumer[0x80]{};
  *reinterpret_cast<void**>(consumer)=base+0x9b3f0;*reinterpret_cast<void**>(consumer+8)=service;
  invitation=std::wstring(width,L'I');reinterpret_cast<void*(__thiscall*)(void*,const wchar_t*,unsigned)>(base+0x8980)(consumer+12,invitation.c_str(),width);
  void* errorTable[]={reinterpret_cast<void*>(clone),nullptr,reinterpret_cast<void*>(invite_error),nullptr,reinterpret_cast<void*>(destroy)};Receiver errorObject{errorTable,1};*reinterpret_cast<void**>(consumer+0x74)=&errorObject;
  void* successTable[]={reinterpret_cast<void*>(clone),nullptr,reinterpret_cast<void*>(invite_success),nullptr,reinterpret_cast<void*>(destroy)};Receiver successObject{successTable,0};*reinterpret_cast<void**>(consumer+0x4c)=&successObject;
  closure[2]=reinterpret_cast<unsigned>(storage);closure[13]=reinterpret_cast<unsigned>(consumer);closure[14]=3;
  event[5]=outcome==3?0:2;event[6]=reinterpret_cast<unsigned>(inputs);void* eventPtr=event;long status=outcome==2?static_cast<long>(0x80004005u):0;
  notifications=errors=clones=destructions=0;throwCallback=throwing;int caught=0;
  try{complete(closure,&eventPtr,&status);}catch(int n){caught=n;}
  bool failed=outcome!=1;
  check(errors==unsigned(failed)&&notifications==unsigned(!failed),"one invitation terminal callback");
  check(caught==(throwing?73:0),"callback exception propagation");check(clones==2&&destructions==2,"native callback copies freed once");
  check(*reinterpret_cast<void**>(consumer+0x74)==&errorObject&&*reinterpret_cast<void**>(consumer+0x4c)==&successObject,"borrowed callbacks unchanged");
  if(outcome==0||outcome==2)check(!memcmp(old,games,12),"old list retained");
  else check(games->size()==(outcome==1?2u:0u),"new list committed");
  check(reinterpret_cast<WMap*>(service+0x660+0x68)->at(L"mod_name")== (outcome==1?L"game-mod":L"chat-mod"),"invitation selection cache");
  reinterpret_cast<void(__thiscall*)(void*)>(base+0x2d10)(consumer+12);destroyDto(service+0x660);
  reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(games);reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(chats);games->~Vec();chats->~Vec();dtor(game);dtor(chat);++cases;
 }
 std::cout<<"PASS "<<cases<<" actual invitation-search consumer cases; native copy/error/success/unwind; no network session or game\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
