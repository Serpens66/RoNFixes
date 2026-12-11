#include "game/ee2024/build.hpp"
#include <windows.h>
#include <string>
#include <vector>
#include <iostream>
#include <stdexcept>
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
unsigned char* base;unsigned notifications,getters;const char* incomingId;const char* numeric;
struct Entity{const char* id;const char* type;};Entity owner{"owner","title_player_account"};
long __stdcall id_get(void*,const char** out){++getters;*out=incomingId;return 0;}
long __stdcall owner_get(void*,const Entity** out){++getters;*out=&owner;return 0;}
long __stdcall members_get(void*,unsigned* n,const Entity** out){++getters;*n=0;*out=nullptr;return 0;}
long __stdcall max_get(void*,unsigned* n){++getters;*n=8;return 0;}
long __stdcall connection_get(void*,const char** out){++getters;*out="connection";return 0;}
const char* searchKeys[]={"number_key1","string_key10","string_key11"};const char* privateKeys[]={"1"};
long __stdcall search_keys(void*,unsigned* n,const char*** out){++getters;*n=3;*out=searchKeys;return 0;}
long __stdcall private_keys(void*,unsigned* n,const char*** out){++getters;*n=1;*out=privateKeys;return 0;}
long __stdcall search_value(void*,const char* k,const char** out){++getters;*out=!strcmp(k,"number_key1")?numeric:!strcmp(k,"string_key10")?"Lobby":"EOP";return 0;}
long __stdcall private_value(void*,const char*,const char** out){++getters;*out="EOP";return 0;}
void __fastcall completed(void*,void*,long* result){check(*result==0,"completion result");++notifications;}
struct Patch{void** slot;void* saved;Patch(unsigned n,void* f):slot((void**)(base+n)),saved(*slot){set(f);}void set(void*f){DWORD old,tmp;check(VirtualProtect(slot,4,PAGE_READWRITE,&old)!=0,"protect");*slot=f;check(VirtualProtect(slot,4,old,&tmp)!=0,"restore protection");}~Patch(){set(saved);}};
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);auto path=std::filesystem::canonical(argv[1]);auto identity=rf::inspect_binary(path);
 check(identity.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&identity.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&identity.age==1&&identity.machine==0x14c,"identity");
 base=(unsigned char*)LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);check(base,"load");
 Patch a(0x9820c,(void*)id_get),b(0x981e0,(void*)owner_get),c(0x98204,(void*)members_get),d(0x981f8,(void*)max_get),e(0x98208,(void*)connection_get),f(0x981e4,(void*)search_keys),g(0x981e8,(void*)search_value),h(0x981ec,(void*)private_keys),i(0x98200,(void*)private_value);
 auto ctor=(void*(__thiscall*)(void*))(base+0xb830);auto dtor=(void(__thiscall*)(void*))(base+0xbb20);
 unsigned cases=0;
 for(bool chat:{false,true})for(unsigned fault=0;fault<4;++fault){
  alignas(4) unsigned char storage[0x500]{};auto manager=storage+0x88;auto game=manager+0x18;auto room=manager+0x184;ctor(game);ctor(room);
  *reinterpret_cast<std::string*>(game+0x11c)="old-game";*reinterpret_cast<std::string*>(room+0x11c)="old-chat";game[0xd0]=room[0xd0]=1;
  auto selected=chat?room:game;auto other=chat?game:room;const std::string prior=chat?"old-chat":"old-game",untouched=chat?"old-game":"old-chat";
  std::string invalid(1,char(0xff));incomingId=fault==3?invalid.c_str():"incoming";numeric=fault==1?"not-a-number":fault==2?"2147483648":"8";
  unsigned closure[16]{};closure[2]=(unsigned)storage;closure[14]=chat;
  void* table[]={nullptr,nullptr,(void*)completed};void** callback=table;closure[13]=(unsigned)&callback;
  unsigned event[6]={1,0,(unsigned)owner.id,(unsigned)owner.type,0x1234,0x5678};void* eventPtr=event;long status=0;
  notifications=getters=0;unsigned caught=0;
  try{((void(__thiscall*)(void*,void**,long*))(base+0x387a0))(closure,&eventPtr,&status);}
  catch(const std::invalid_argument&){caught=1;}catch(const std::out_of_range&){caught=2;}catch(const std::range_error&){caught=3;}
  check(caught==fault,"actual native conversion exception class");check(getters==11,"controlled successful getter path");
  check(notifications==(fault?0u:1u),"failed refresh skips completion");
  check(*reinterpret_cast<std::string*>(selected+0x11c)==(fault?prior:"incoming"),"prior snapshot retained on conversion failure");
  check(*reinterpret_cast<std::string*>(other+0x11c)==untouched,"other lobby untouched");
  incomingId="incoming";numeric="8";notifications=0;
  ((void(__thiscall*)(void*,void**,long*))(base+0x387a0))(closure,&eventPtr,&status);
  check(notifications==1&&*reinterpret_cast<std::string*>(selected+0x11c)=="incoming","repaired retry publishes");
  dtor(game);dtor(room);++cases;
 }
 std::cout<<"PASS "<<cases<<" original Join and initial refresh cases plus repaired retries; SDK getters controlled; no game/network\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
