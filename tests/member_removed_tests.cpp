#include "fixes/multiplayer_member_removed/module.hpp"
#include <windows.h>
#include <cstring>
#include <vector>
#include <iostream>
#include <stdexcept>
#include "member_removed_fixture.hpp"
struct Key {const char* id;const char* type;};
unsigned removes,updates,strings;bool bad,chat;void* expected_proxy;Key* expected_key;unsigned expected_handle;
void require(bool ok){if(!ok)throw std::runtime_error("member removal contract");}
void __fastcall remove_member(void* manager,void*,unsigned handle,Key* key){++removes;if(manager!=static_cast<unsigned char*>(expected_proxy)+0x88||handle!=expected_handle||key!=expected_key)bad=true;}
void __fastcall update_cache(void* manager,void*,void* data,bool is_chat){++updates;chat=is_chat;if(manager!=static_cast<unsigned char*>(expected_proxy)+0x88||data)bad=true;}
void __fastcall assign_string(void*,void*,void*,unsigned length){++strings;if(length)bad=true;}
void jump(unsigned char* p,void* target){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(target)-reinterpret_cast<std::uintptr_t>(p+5));}
int main(){try{
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,0xd0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 auto base=reinterpret_cast<std::uintptr_t>(image);for(const auto& segment:segments)memcpy(image+segment.rva,segment.bytes.data(),segment.bytes.size());
 for(auto r:relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(base-0x10000000);
 jump(image+0xdfa0,reinterpret_cast<void*>(remove_member));jump(image+0xbc50,reinterpret_cast<void*>(update_cache));jump(image+0x7b70,reinterpret_cast<void*>(assign_string));
 using Call=void(__thiscall*)(void*,void*,void*);auto call=reinterpret_cast<Call>(image+0x38ec0);
 auto sdk_equal=reinterpret_cast<bool(__cdecl*)(const Key*,const Key*)>(image+0x34070);
 unsigned mismatches=0,cases=0;
 for(bool patched:{false,true}){
  rf::HookManager hooks(image,0xd0000);if(patched)hooks.install("member_removed",rf::multiplayer_member_removed::hooks_at(base));
  for(bool shared:{false,true})for(unsigned identity=0;identity<4;++identity)for(int status:{-1,0,0x40200})for(unsigned lobby:{17u,18u,19u}){
   char id[]="player",copy[]="player",other[]="other",type[]="title_player_account",typecopy[]="title_player_account",typeother[]="other_type";
   alignas(16) unsigned char proxy[0x600]{};expected_proxy=proxy;
   auto local=reinterpret_cast<Key*>(proxy+0x478);*local={id,type};
   struct Change {unsigned kind,lobby;Key member;} change{4,lobby,{identity&1?other:shared?id:copy,identity&2?typeother:shared?type:typecopy}};
   expected_key=&change.member;expected_handle=lobby;
   auto game=reinterpret_cast<unsigned*>(proxy+0x46c),chat_handle=reinterpret_cast<unsigned*>(proxy+0x470);*game=17;*chat_handle=18;
   *reinterpret_cast<unsigned*>(proxy+0x474)=123;proxy[0x498]=1;
   std::uintptr_t callback[]={0,reinterpret_cast<std::uintptr_t>(proxy)};auto event=&change;
   removes=updates=strings=0;bad=false;chat=false;
   bool same=sdk_equal(local,&change.member);require(same==(identity==0));
   bool selected=patched?same:local->id==change.member.id;
   if(status>=0&&selected!=same)++mismatches;
   call(callback,&event,&status);
   bool cleared=status>=0&&selected&&(lobby==17||lobby==18);
   require(!bad&&removes==(status>=0&&!selected?1u:0u)&&updates==(cleared?1u:0u)&&strings==(cleared&&lobby==17?1u:0u));
   require(*game==(cleared&&lobby==17?0u:17u)&&*chat_handle==(cleared&&lobby==18?0u:18u));
   require(*reinterpret_cast<unsigned*>(proxy+0x474)==(cleared&&lobby==17?0u:123u)&&proxy[0x498]==(cleared&&lobby==17?0:1));
   if(cleared)require(chat==(lobby==18));++cases;
  }
 }
 require(cases==144&&mismatches==12); // Copied self IDs and aliased IDs with a different type.
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS 144 original/patched native MemberRemoved cases. Original misclassifies 12 nonnegative cases; patched selection matches native SDK EntityKeysEqual. Negative status, game/chat/unknown handles, equal strings in separate buffers, distinct IDs/types and native ClearLobbyData stores checked. Cache/string/removal callees are stubs; no Steam session.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
