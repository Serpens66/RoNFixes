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

void* realNew{};void* realDelete{};void* realArrayDelete{};void* nativeUpdate{};
void* owned[4096]{};unsigned live{},allocationCalls{},failureIndex{},updateCalls{};bool inUpdate{},injected{},tracking{};
void* __cdecl allocate(unsigned n){
 if(inUpdate&&++allocationCalls==failureIndex){injected=true;throw std::bad_alloc();}
 auto p=reinterpret_cast<void*(__cdecl*)(unsigned)>(realNew)(n);
 if(tracking){if(live==4096)std::terminate();owned[live++]=p;}return p;
}
void forget(void* p){if(!p)return;for(unsigned i=0;i<live;++i)if(owned[i]==p){owned[i]=owned[--live];return;}}
void __cdecl release(void* p,unsigned n){forget(p);reinterpret_cast<void(__cdecl*)(void*,unsigned)>(realDelete)(p,n);}
void __cdecl release_array(void* p){forget(p);reinterpret_cast<void(__cdecl*)(void*)>(realArrayDelete)(p);}
void __fastcall measured_update(void* manager,void*,const Search* data,unsigned count,bool chat){
 allocationCalls=0;injected=false;inUpdate=true;
 try{reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(nativeUpdate)(manager,data,count,chat);}
 catch(...){inUpdate=false;updateCalls=allocationCalls;throw;}
 inUpdate=false;updateCalls=allocationCalls;
}
struct Properties{char** keys;char** values;unsigned count;};
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);
 base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 auto identity=rf::inspect_binary(path);check(rf::multiplayer_search_recovery::supported(identity),"identity");
 rf::HookManager hooks(base,identity.image_size);auto requests=rf::multiplayer_search_recovery::hooks_at(reinterpret_cast<std::uintptr_t>(base));hooks.validate(requests);
 nativeTidy=base+0x109b0;
 hooks.install("allocator",std::vector<rf::HookRequest>{
 {"new",0x86496,{0x55,0x8b,0xec,0xeb,0x0d},rf::HookKind::inline_hook,reinterpret_cast<void*>(allocate),&realNew},
 {"delete",0x864c6,{0x55,0x8b,0xec,0xff,0x75,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(release),&realDelete},
 {"delete-array",0x86811,{0xe9,0xd9,0x0b,0x00,0x00},rf::HookKind::inline_hook,reinterpret_cast<void*>(release_array),&realArrayDelete}});
 hooks.install("search_recovery",requests);
 hooks.install("measure_update",std::vector<rf::HookRequest>{{"measure_original_update",0xe1d0,{0x55,0x8b,0xec,0x6a,0xff},rf::HookKind::inline_hook,reinterpret_cast<void*>(measured_update),&nativeUpdate}});
 auto ctor=reinterpret_cast<void*(__thiscall*)(void*)>(base+0xb830);auto dtor=reinterpret_cast<void(__thiscall*)(void*)>(base+0xbb20);
 auto update=reinterpret_cast<void(__thiscall*)(void*,const Search*,unsigned,bool)>(nativeUpdate);
 auto writer=reinterpret_cast<void*(__thiscall*)(Properties*,const WMap*,int,int,int,int,const std::wstring*,const std::wstring*,const std::string*,const std::wstring*,int)>(base+0x2e430);
 auto propertyDtor=reinterpret_cast<void(__thiscall*)(Properties*)>(base+0x2ff90);
 unsigned cases=0;
 // Fresh caches exercise malformed numeric attributes through the original decoder.
 for(bool uncached:{true})for(bool heap:{false,true}){
  for(unsigned fault=0;fault<8;++fault){
   alignas(4) unsigned char service[0x900]{};auto storage=service+0x2c8;auto manager=storage+0x88;
   auto games=new(manager)Vec;auto chats=new(manager+12)Vec;auto game=manager+0x18;auto chat=manager+0x184;ctor(game);ctor(chat);
   std::string ids[2]={heap?std::string(45,'g'):"game",heap?std::string(45,'c'):"chat"};
   for(unsigned i=0;i<2;++i){auto lobby=i?chat:game;*reinterpret_cast<std::string*>(lobby+0x11c)=ids[i];(*reinterpret_cast<Map*>(lobby+0xd4))["mod_desc"]="valid";(*reinterpret_cast<Map*>(lobby+0xf4))["mod_name"]=i?"chat-mod":"game-mod";lobby[0xd0]=1;}
   Search inputs[2]{};inputs[0].id=ids[0].c_str();inputs[1].id=ids[1].c_str();
   update(manager,inputs+1,1,false);unsigned char old[12];memcpy(old,games,12);
   game[0xd0]=chat[0xd0]=1;
   // Distinct IDs force the original uncached-result branch; properties come from its native writer.
   std::string freshIds[2]={heap?std::string(45,'a'):"fresh-a",heap?std::string(45,'b'):"fresh-b"};
   const char* ownerEntity[2]={"owner","title_player_account"};
   std::wstring invite=L"invite",visibility=L"public",fallback=L"fallback";std::string owner="owner";
   Properties properties[2]{};
   if(uncached)for(unsigned i=0;i<2;++i){
    WMap publicData{{L"name",L"Lobby"},{L"mod_name",i?L"chat-mod":L"game-mod"}};
    writer(&properties[i],&publicData,-1,0,8,3,&invite,&visibility,&owner,&fallback,8);
    inputs[i].id=freshIds[i].c_str();inputs[i].connection="connection";inputs[i].owner=ownerEntity;
    inputs[i].max=8;inputs[i].count=0;inputs[i].property_count=properties[i].count;
    inputs[i].keys=const_cast<const char**>(properties[i].keys);inputs[i].values=const_cast<const char**>(properties[i].values);
   }
   const Search validSecond=inputs[1];std::string invalid(1,static_cast<char>(-1));
   const char* invalidOwner[2]={invalid.c_str(),"title_player_account"};
   std::string badPayload="mod_name:"+invalid+";";
   std::vector<const char*> changedValues(inputs[1].values,inputs[1].values+inputs[1].property_count);
   if(fault==1)inputs[1].id=invalid.c_str();
   if(fault==2)inputs[1].owner=invalidOwner;
   if(fault==3)inputs[1].connection=invalid.c_str();
   if(fault>=4&&fault<6){
    bool found=false;for(unsigned i=0;i<inputs[1].property_count;++i){
     if((fault==4&&!strcmp(inputs[1].keys[i],"string_key10"))||(fault==5&&strstr(inputs[1].values[i],"mod_name:"))){changedValues[i]=fault==4?invalid.c_str():badPayload.c_str();found=true;break;}
    }
    check(found,"native writer field located");inputs[1].values=changedValues.data();
   }
   if(fault>=6){
    bool found=false;for(unsigned i=0;i<inputs[1].property_count;++i)if(!strcmp(inputs[1].keys[i],"number_key1")){
     changedValues[i]=fault==6?"not-a-number":"2147483648";found=true;break;
    }
    check(found,"numeric field located");inputs[1].values=changedValues.data();
   }
   unsigned closure[16]{},event[8]{};alignas(4) unsigned char consumer[0x78]{};
   *reinterpret_cast<void**>(consumer)=base+0x9b2a0;
   *reinterpret_cast<void**>(consumer+8)=service;*reinterpret_cast<unsigned*>(consumer+12)=0;
   void* errorTable[]={nullptr,nullptr,reinterpret_cast<void*>(error)};void** errorObject=errorTable;*reinterpret_cast<void**>(consumer+0x5c)=&errorObject;
   void* successTable[]={nullptr,nullptr,reinterpret_cast<void*>(success)};void** successObject=successTable;*reinterpret_cast<void**>(consumer+0x34)=&successObject;
   closure[2]=reinterpret_cast<unsigned>(storage);closure[13]=reinterpret_cast<unsigned>(consumer);closure[14]=3;
   event[5]=2;event[6]=reinterpret_cast<unsigned>(inputs);void* eventPtr=event;long status=0;
   // Setup edits use the fixture CRT; account only for native search allocations.
   // GetMemberDTO clears this audited dirty byte; rearm it for equal first-use traces.
   if(uncached)base[0xc3398+0x60]=1;
   tracking=true;notifications=errors=0;throwCallback=false;expectedSize=2;failureIndex=0;
   unsigned numericException=0;
   try{reinterpret_cast<void(__thiscall*)(void*,void**,long*)>(base+0x38680)(closure,&eventPtr,&status);}
   catch(const std::invalid_argument&){numericException=1;}
   catch(const std::out_of_range&){numericException=2;}
   check(numericException==0,"numeric error handled by recovery");
   check(!injected,"no allocation fault injection");
   if(fault){
    check(errors==1&&notifications==0,"malformed result reports one error");
    check(!memcmp(old,games,12),"malformed second result restores old list");
   }else check(errors==0&&notifications==1&&games->size()==2,"valid control");
   inputs[1]=validSecond;
   failureIndex=0;notifications=errors=0;
   reinterpret_cast<void(__thiscall*)(void*,void**,long*)>(base+0x38680)(closure,&eventPtr,&status);
   check(errors==0&&notifications==1&&games->size()==2,"retry succeeds");
   reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(games);reinterpret_cast<void(__thiscall*)(void*)>(nativeTidy)(chats);games->~Vec();chats->~Vec();dtor(game);dtor(chat);tracking=false;if(uncached){propertyDtor(&properties[0]);propertyDtor(&properties[1]);}
   std::cout<<"OBSERVE uncached="<<uncached<<" heap="<<heap<<" fault="<<fault<<" tracked_live="<<live<<"\n";
   check(live==0,"all tracked native allocations freed");++cases;
  }
 }
 hooks.remove("measure_update");check(nativeUpdate==nullptr,"update trampoline cleared");hooks.remove("search_recovery");hooks.remove("allocator");check(hooks.count()==0,"hooks removed");
 std::cout<<"PASS "<<cases<<" numeric search recovery cases plus retries; no game or network session\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
