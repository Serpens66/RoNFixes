#include <windows.h>
#include <cstring>
#include <cwchar>
#include <iostream>
#include <vector>
#include "host_roles_fixture.hpp"
#include "fixes/multiplayer_host_roles/module.hpp"
using byte=unsigned char;
byte* host_image;bool use_native_host=false;byte* image;void* expected_sys;void* expected_manager;void* expected_dto;
unsigned post_pending,manager_calls,assign_calls,apply_calls,host_calls,cases;
bool owner_changed;bool compare_markers=false;
template<class T>T& at(void* p,unsigned off){return *reinterpret_cast<T*>(static_cast<byte*>(p)+off);}
void check(bool value,unsigned line){if(!value){std::cerr<<"FAIL publication case="<<cases<<" line="<<line<<std::endl;ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
void jump(unsigned rva,void* target){image[rva]=0xe9;at<unsigned>(image,rva+1)=static_cast<unsigned>(reinterpret_cast<uintptr_t>(target)-reinterpret_cast<uintptr_t>(image+rva+5));}
void __cdecl log_format(void*,const wchar_t*,...){}
void __fastcall log_line(void*,void*,void*){}
void __fastcall string_close(void*,void*){}
void __fastcall manager_update(void* self,void*,void* dto){require(self==expected_manager&&dto==expected_dto);++manager_calls;at<unsigned>(self,0x64)=post_pending;}
int __fastcall compare_owner(void* old_owner,void*,void* new_owner){return compare_markers ? int(at<unsigned>(old_owner,0)!=at<unsigned>(new_owner,0)) : (owner_changed?1:0);}
void __fastcall host_update(void* self,void*,void* owner){require(self==expected_sys);if(!use_native_host)++host_calls;if(use_native_host)reinterpret_cast<void(__thiscall*)(void*,void*)>(host_image+0x19540)(self,owner);}
void* __fastcall assign_dto(void* dest,void*,void* source){require(dest==static_cast<byte*>(expected_sys)+0xd0&&source==expected_dto);++assign_calls;memcpy(dest,source,0xd0);return dest;}
void __fastcall apply_lobby(void* manager,void* dto){require(manager==expected_manager&&dto==expected_dto);++apply_calls;}
void* __fastcall log_ctor(void* self,void*,const char*){memset(self,0,20);return self;}
void* __fastcall log_append(void* self,void*,const wchar_t*){return self;}
const char* __fastcall log_chars(void*,void*){return "host-probe";}
void host_jump(unsigned rva,void* target){host_image[rva]=0xe9;at<unsigned>(host_image,rva+1)=static_cast<unsigned>(reinterpret_cast<uintptr_t>(target)-reinterpret_cast<uintptr_t>(host_image+rva+5));}
void set_id(void* value,unsigned id){memset(value,0,24);at<unsigned>(value,0)=id;at<unsigned>(value,16)=1;at<unsigned>(value,20)=7;}
unsigned observed_callbacks=0;
unsigned __fastcall observe_join_result(const void*,unsigned result){return result;}
void check_staging_owner_guard(rf::HookManager& manager) {
 const unsigned callers[]{0xbaee1,0xbc3bd,0xbdfb9};
 // The relocated caller instruction uses the real ABI and outer return
 // address. Only the game continuation is replaced by a result observer.
 const byte frame[]{0x55,0x8b,0xec};
 std::memcpy(image+0x55f230,frame,sizeof(frame));
 jump(0x55f233,image+0x55f454);
 const byte call_join[]{0xe8,0x27,0x33,0,0,0x5d,0xc3};
 std::memcpy(image+0x55f454,call_join,sizeof(call_join));
 jump(0x562780,reinterpret_cast<void*>(observe_join_result));
 for(unsigned caller:callers){
  image[caller]=0xe8;
  at<unsigned>(image,caller+1)=0x55f230-(caller+5);
  image[caller+5]=0xc3;
 }
 auto guard=rf::multiplayer_host_roles::staging_join_hooks_at(reinterpret_cast<std::uintptr_t>(image));
 const wchar_t* values[]{L"id",L"other",L"",L"own_long_identity",L"own_long_identitY"};
 auto set_user=[](void* target,const wchar_t* id){
  const auto length=static_cast<unsigned>(std::wcslen(id));
  if(length<8)std::memcpy(target,id,(length+1)*sizeof(wchar_t));
  else at<const wchar_t*>(target,0)=id;
  at<unsigned>(target,16)=length;
  at<unsigned>(target,20)=length<8?7:length;
 };
 unsigned checks=0;
 for(bool fixed:{false,true}){
  if(fixed)manager.install("staging owner",guard);
  for(unsigned caller:callers)for(const auto* local:values)for(const auto* owner:values){
   alignas(void*) byte dto[0x90]{};
   set_user(dto,local);
   set_user(dto+0x78,owner);
   constexpr unsigned success=0x5a5a0001;
   const auto result=reinterpret_cast<unsigned(__fastcall*)(const void*,unsigned)>(image+caller)(dto,success);
   const bool reject=fixed && caller==callers[0] && *local && std::wcscmp(local,owner)==0;
   require(result==(reject?success-1:success));
   ++checks;
  }
 }
 manager.remove("staging owner");
 require(std::memcmp(image+0x55f454,call_join,sizeof(call_join))==0);
 std::cout<<"PASS staging local-owner gate: "<<checks<<" native call-site comparisons\n";
}
void __fastcall observe_published_roles(void*,void*,void* host){
 auto* sys=static_cast<byte*>(expected_sys);
 require(at<void*>(sys,0x2c)==host);
 require((at<unsigned>(sys,0x58)&1)==unsigned(at<void*>(sys,0x28)==host));
 for(unsigned i=0;i<at<unsigned>(sys,4);++i){void* player=at<void*>(sys,8+i*4);require((at<unsigned>(player,0x20)&1)==unsigned(player==host));}
 require(at<unsigned>(sys,0xe8)!=at<unsigned>(host,0x2c)); // Notification precedes DTO publication.
 ++host_calls;++observed_callbacks;
}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xb00000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=static_cast<unsigned>(reinterpret_cast<uintptr_t>(image)-0x400000);
 jump(0x61cf40,reinterpret_cast<void*>(string_close));jump(0x2cd30,reinterpret_cast<void*>(compare_owner));
 jump(0x4b5b0,reinterpret_cast<void*>(assign_dto));jump(0x562c70,reinterpret_cast<void*>(apply_lobby));
 at<void*>(image,0x6c5010)=reinterpret_cast<void*>(host_update);
 unsigned suppressed=0,published=0;
 for(bool remote:{false,true})for(unsigned before:{0u,1u,8u})for(post_pending=0;post_pending<=2;++post_pending)
 for(bool event_flag:{false,true})for(bool changed:{false,true}){
  byte sys[0x400]{},manager[0x80]{},online[0x30]{},data[4]{},instance[4]{},update[0x134]{};
  void* net_table[48]{};void* manager_table[14]{};void* capture=sys;
  net_table[0xb4/4]=reinterpret_cast<void*>(log_line);net_table[0xbc/4]=reinterpret_cast<void*>(log_format);
  manager_table[0x34/4]=reinterpret_cast<void*>(manager_update);
  at<void*>(sys,0)=net_table;at<void*>(manager,0)=manager_table;at<unsigned>(manager,0x64)=before;
  at<void*>(online,0x28)=manager;at<void*>(data,0)=online;at<void*>(instance,0)=data;
  at<void*>(image,0xa335c8)=sys;at<void*>(image,0x8c4b40)=instance;
  expected_sys=sys;expected_manager=manager;expected_dto=update+0x64;
  at<unsigned>(update,0x30)=7;at<unsigned>(update,0x78)=7;
  // Distinct member-vector markers make a skipped DTO assignment visible.
  at<unsigned>(sys,0x12c)=0x1111;at<unsigned>(expected_dto,0x5c)=0x2222;
  manager_calls=assign_calls=apply_calls=host_calls=0;owner_changed=changed;
  if(remote)reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(image+0x4b080)(&capture,update,event_flag);
  else reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0x4abd0)(&capture,expected_dto);
  const bool publish=!remote||post_pending==0;
  require(manager_calls==1&&assign_calls==unsigned(publish)&&apply_calls==unsigned(publish));
  require(host_calls==unsigned(remote&&publish&&changed));
  require(at<unsigned>(sys,0x12c)==(publish?0x2222u:0x1111u));
  if(publish)++published;else ++suppressed;++cases;
 }
 require(cases==72&&suppressed==24&&published==48);
 std::cout<<"PASS original roster publication: cases="<<cases<<" suppressed_remote="<<suppressed<<" published="<<published<<" post_callback_pending_controls_branch=1\n";
 std::cout<<"LIMIT original callback bodies; LobbyManager update, DTO assignment, owner comparison/notification, UI update and logging are adapters; no actual SDK, map contents, allocations, exception unwind or in-game test.\n";
 // Exercise successive callbacks on the same synthetic state. The comparator
 // now observes owner markers copied by the DTO adapter, rather than a fixed result.
 host_image=static_cast<byte*>(VirtualAlloc(nullptr,0x120000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(host_image);
 for(auto& segment:host_segments)memcpy(host_image+segment.rva,segment.bytes.data(),segment.bytes.size());
 for(auto r:host_relocs)at<unsigned>(host_image,r)+=static_cast<unsigned>(reinterpret_cast<uintptr_t>(host_image)-0x10000000);
 host_jump(0x33a0,reinterpret_cast<void*>(log_ctor));host_jump(0x9670,reinterpret_cast<void*>(log_append));
 host_jump(0x13ad0,reinterpret_cast<void*>(log_chars));host_jump(0x35a0,reinterpret_cast<void*>(string_close));
 rf::HookManager net_manager(host_image,0x120000),rise_manager(image,0xb00000);
 auto net_requests=rf::multiplayer_host_roles::net_hooks_at(reinterpret_cast<uintptr_t>(host_image));
 net_requests.resize(1); // Other three sites have separate native fixtures.
 auto rise_requests=rf::multiplayer_host_roles::rise_hooks_at(reinterpret_cast<uintptr_t>(image),reinterpret_cast<uintptr_t>(host_image));
 net_manager.install("host_roles",net_requests);rise_manager.install("host_roles",rise_requests);
 require(net_manager.count()==1&&rise_manager.count()==1);
 use_native_host=true;compare_markers=true;unsigned sequences=0;unsigned host_controls=0;
 for(unsigned pending:{1u,8u})for(bool event_flag:{false,true})for(unsigned next_owner:{2u,3u})for(unsigned local_index=0;local_index<3;++local_index){
  byte sys[0x400]{},manager[0x80]{},online[0x30]{},data[4]{},instance[4]{},update[0x134]{};
  void* net_table[48]{};void* manager_table[14]{};void* capture=sys;
  net_table[0xb4/4]=reinterpret_cast<void*>(log_line);net_table[0xbc/4]=reinterpret_cast<void*>(log_format);
  manager_table[0x34/4]=reinterpret_cast<void*>(manager_update);
  at<void*>(sys,0)=net_table;at<void*>(manager,0)=manager_table;
  at<void*>(online,0x28)=manager;at<void*>(data,0)=online;at<void*>(instance,0)=data;
  at<void*>(image,0xa335c8)=sys;at<void*>(image,0x8c4b40)=instance;
  expected_sys=sys;expected_manager=manager;expected_dto=update+0x64;
  at<unsigned>(update,0x30)=7;at<unsigned>(update,0x78)=7;
  byte players[3][0xb0]{};
  for(unsigned i=0;i<3;++i){set_id(players[i]+0x2c,i+1);at<void*>(sys,8+i*4)=players[i];}
  at<unsigned>(sys,4)=3;at<void*>(sys,0x28)=players[local_index];at<unsigned>(sys,0x58)=unsigned(local_index==0);at<void*>(sys,0x2c)=players[0];
  at<unsigned>(players[0],0x20)=1;
  void* messenger_table[6]{};void* messenger=messenger_table;messenger_table[5]=reinterpret_cast<void*>(observe_published_roles);at<void*>(sys,0x5c)=&messenger;
  set_id(sys+0xe8,1);set_id(static_cast<byte*>(expected_dto)+0x18,next_owner);
  at<unsigned>(sys,0x12c)=0x1111;at<unsigned>(expected_dto,0x5c)=0x2222;
  manager_calls=assign_calls=apply_calls=host_calls=0;post_pending=pending;
  reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(image+0x4b080)(&capture,update,event_flag);
  require(at<unsigned>(sys,0xe8)==1&&host_calls==0&&assign_calls==0);
  post_pending=0;
  reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0x4abd0)(&capture,expected_dto);
  require(at<unsigned>(sys,0xe8)==next_owner&&host_calls==1&&assign_calls==1);
  reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(image+0x4b080)(&capture,update,event_flag);
  require(manager_calls==3&&assign_calls==2&&apply_calls==2&&host_calls==1);
  require(at<unsigned>(sys,0x12c)==0x2222);
  require(at<void*>(sys,0x2c)==players[next_owner-1]&&(at<unsigned>(sys,0x58)&1)==unsigned(local_index==next_owner-1));++sequences;
  reinterpret_cast<void(__thiscall*)(void*,void*)>(image+0x4abd0)(&capture,expected_dto);
  require(host_calls==1); // Repeating an unchanged local completion must not notify.
  // Control: when the original remote callback observes the owner difference,
  // the real NetLib function selects the new local host and sets hosting.
  set_id(sys+0xe8,1);
  reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(image+0x4b080)(&capture,update,event_flag);
  require(host_calls==2&&at<void*>(sys,0x2c)==players[next_owner-1]);
  require((at<unsigned>(sys,0x58)&1)==unsigned(local_index==next_owner-1)&&(at<unsigned>(players[next_owner-1],0x20)&1)==1);
  ++host_controls;
  // An owner not present in the roster leaves no host pointer. Capture this
  // separately; keeping the previous hosting flag is observed, not prescribed.
  set_id(static_cast<byte*>(expected_dto)+0x18,4);
  reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(image+0x4b080)(&capture,update,event_flag);
  require(host_calls==2&&at<void*>(sys,0x2c)==nullptr);
  require((at<unsigned>(sys,0x58)&1)==0&&at<unsigned>(sys,0xe8)==4);
  reinterpret_cast<void(__thiscall*)(void*,void*,bool)>(image+0x4b080)(&capture,update,event_flag);
  require(host_calls==2&&at<void*>(sys,0x2c)==nullptr);
 }
 require(sequences==24&&observed_callbacks==48);
 std::cout<<"PASS candidate callback sequences: cases="<<sequences<<" owner_notification_delivered=24 unchanged_local_no_repeat=24 members_recovered=24\n";
 std::cout<<"LIMIT synthetic owner markers and selected event order; does not prove SDK reachability or absence of another host repair path.\n";
 require(host_controls==24);
 std::cout<<"PASS native host state: corrected_sequences=24 control_migrations=24 original_net_host_function=1\n";
 std::cout<<"PASS native absent owner: cases=24 null_host_pointer=24 cleared_hosting_flag=24 repeated_dto_does_not_retry=24\n";
 std::cout<<"LIMIT small valid synthetic IDs, normal return and synthetic messenger observer; no real NetDaemon, native string logging, exceptions or SDK reachability tested.\n";
 std::cout<<"PASS composed role/publication callbacks: observed=48 roles_consistent_before_dto_assignment=1\n";
 net_manager.remove("host_roles");rise_manager.remove("host_roles");
 check_staging_owner_guard(rise_manager);
 require(std::memcmp(host_image+0x19665,"\x8b\x43\x2c\x85\xc0",5)==0);
 std::cout<<"PASS actual RoNFixes hooks installed, exercised and removed: net=1 rise=1\n";
 VirtualFree(host_image,0,MEM_RELEASE);VirtualFree(image,0,MEM_RELEASE);return 0;
}
