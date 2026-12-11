#include "fixes/multiplayer_ready_slot_guard/module.hpp"
#include "fixes/multiplayer_connection_deadline/ready_cancel.hpp"
#include <Windows.h>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include <vector>
#include "ready-slot-fixture.hpp"
#include "connection-timer-fixture.hpp"
#include "countdown-resume-fixture.hpp"
using byte=unsigned char;
static bool is_host;
static unsigned requests,lookups;
static int requested_id;
static bool session_live;
static unsigned retire_at_timer;
static bool live_session(void*) noexcept{return session_live;}
static unsigned validations,sends,starts,stops,disabled,blocked,apply_enabled,start_enabled,countdowns;
static bool transfer_ok;
static int sent_slot;
static byte* active_window;
static void* active_slots;
static void* start_control;
static void require(bool b){if(!b)throw std::runtime_error("Ready slot guard assertion");}
template<class T>static T& at(void* p,unsigned n){return *reinterpret_cast<T*>(static_cast<byte*>(p)+n);}
static void jump(byte* p,void* target){p[0]=0xe9;at<std::uint32_t>(p,1)=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(target)-reinterpret_cast<std::uintptr_t>(p+5));}
static void __fastcall sound(void*,void*,int){}
static bool __fastcall hosting(void*,void*){return is_host;}
static void* __fastcall id(void*,void*,void* out){++lookups;std::memset(out,0,24);at<wchar_t>(out,0)=L'B';at<unsigned>(out,16)=1;at<unsigned>(out,20)=7;return out;}
static int __fastcall compare(void* a,void*,void* b){return at<wchar_t>(a,0)-at<wchar_t>(b,0);}
static void __fastcall request(void*,void*,int control,int state){require(state==1);++requests;requested_id=control;}
static int __fastcall validate(void* self,void*){require(self==active_window);++validations;return transfer_ok?1:0;}
static void __fastcall timer_start(void* self,void*){require(self==active_window+0x3420);++starts;if(retire_at_timer==2)session_live=false;}
static void __fastcall timer_stop(void* self,void*){require(self==active_window+0x25a4 || self==active_window+0x33e8 || self==active_window+0x33b8 || self==active_window+0x3420);++stops;if(retire_at_timer==1)session_live=false;}
static void* __fastcall find_control(void* self,void*,void*,int flag){require(self==active_window+0x25d4 && flag==0);return start_control;}
static void __fastcall disable(void* self,void*,int value){require(self==start_control && value==0);++disabled;}
static void __fastcall block_settings(void* self,void*){require(self==active_window);++blocked;}
static void __fastcall send_player(void* self,void*,int slot,bool flag){require(self==active_slots && !flag);++sends;sent_slot=slot;}
static void __fastcall apply_enable(void* self,void*){require(self==active_window);++apply_enabled;}
static void __fastcall start_enable(void* self,void*){require(self==active_window);++start_enabled;}
static int __fastcall countdown_observer(void* self,void*,int value){require(self==active_window && value==1);++countdowns;return 0;}
static unsigned cancel_keys,cancel_chats,cancel_closes;
static void __fastcall cancel_key(void*,void*){++cancel_keys;}
static void __fastcall cancel_chat(void* self,void*,void*,void*,void*){require(self==active_window);++cancel_chats;}
static void __fastcall cancel_close(void* self,void*){require(at<unsigned>(self,0)==0);++cancel_closes;}
int main(){try{
 auto image=static_cast<byte*>(VirtualAlloc(nullptr,0xa40000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image);
 std::memcpy(image+0x1bc858,cancel_resume,sizeof(cancel_resume));
 std::memcpy(image+0x1bc983,cancel_cleanup,sizeof(cancel_cleanup));
 // The prologue is installed later, after the timer observer cases finish.
 for(auto r:cancel_relocs)if(r>=0x1bc858)at<std::uint32_t>(image,r)+=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image)-0x400000);
 std::memcpy(image+0x1c5920,ready_bytes,sizeof(ready_bytes));
 std::memcpy(image+0x1c31f0,timer_bytes,sizeof(timer_bytes));
 for(auto r:timer_relocs)at<std::uint32_t>(image,r)+=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image)-0x400000);
 jump(image+0x1ae5a0,reinterpret_cast<void*>(apply_enable));
 jump(image+0x1bbd80,reinterpret_cast<void*>(start_enable));
 jump(image+0x1bc400,reinterpret_cast<void*>(countdown_observer));
 for(auto r:ready_relocs)at<std::uint32_t>(image,r)+=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image)-0x400000);
 jump(image+0x57f770,reinterpret_cast<void*>(sound));
 jump(image+0x2cd30,reinterpret_cast<void*>(compare));
 jump(image+0x1bbbb0,reinterpret_cast<void*>(request));
 jump(image+0x1bb2c0,reinterpret_cast<void*>(validate));
 jump(image+0x1381d0,reinterpret_cast<void*>(timer_start));
 jump(image+0x1382e0,reinterpret_cast<void*>(timer_stop));
 jump(image+0x654110,reinterpret_cast<void*>(disable));
 jump(image+0x1bbec0,reinterpret_cast<void*>(block_settings));
 jump(image+0x54ec40,reinterpret_cast<void*>(send_player));
 FlushInstructionCache(GetCurrentProcess(),image,0xa40000);
 auto spec=rf::multiplayer_ready_slot_guard::hooks(reinterpret_cast<std::uintptr_t>(image));
 rf::HookManager manager(image,0xa40000);
 bool rollback=false;try{manager.install_test_failure("ready_slot",spec,0);}catch(const std::runtime_error&){rollback=true;}
 require(rollback && manager.count()==0);
 byte sys[0x40]{},player[0x40]{},window[0x3500]{},controls[6][0x300]{},slots[8][0x3b]{};
 void* sysvt[5]{};sysvt[4]=reinterpret_cast<void*>(hosting);at<void*>(sys,0)=sysvt;
 void* playervt[10]{};playervt[9]=reinterpret_cast<void*>(id);at<void*>(player,0)=playervt;
 for(unsigned n=0;n<6;++n)at<void*>(window,0x21ec+n*4)=controls[n];
 for(auto& slot:slots){at<wchar_t>(slot,0)=L'A';at<unsigned>(slot,16)=1;at<unsigned>(slot,20)=7;}
 at<void*>(image,0x80622c)=slots;
 auto entry=reinterpret_cast<int(__thiscall*)(void*,int)>(image+0x1c5920);
 active_window=window;active_slots=slots;start_control=controls[0];
 void* playersvt[0x428/4]{};playersvt[0x424/4]=reinterpret_cast<void*>(find_control);
 at<void*>(window,0x25d4)=playersvt;
 byte strings[24]{};at<void*>(strings,16)=image;at<void*>(image,0x806378)=strings;
 unsigned cases=0,baseline_invalid_requests=0,matched_cases=0;
 for(bool patched:{false,true}){
  if(patched)manager.install("ready_slot",spec);
  for(unsigned missing=0;missing<3;++missing)for(bool host:{false,true})for(int control:{-2,-1,0,3}){
   // The baseline null-sys branch would fault; only exercise its fixed negative-ID path.
   if(missing==2 && (!patched || control>=0))continue;
   is_host=host;requests=lookups=0;requested_id=99;
   at<void*>(image,0xa335c8)=missing==2?nullptr:sys;
   at<void*>(sys,0x28)=missing==1?nullptr:player;
   require(entry(window,control)==0);
   const bool expected_request=host && !(patched && control<0);
   require(requests==(expected_request?1u:0u));
   if(requests){require(requested_id==control);if(control<0)++baseline_invalid_requests;}
   require(lookups==(control<0 && missing==0?8u:0u));
   for(auto& slot:slots)require(slot[0x3a]==0);
   ++cases;
  }
  // Compare valid local-slot transitions with and without the installed guard.
  // Callees are explicit observers; the original handler selects and changes Ready.
  for(unsigned local=0;local<8;++local)for(bool host:{false,true})for(unsigned ready:{0u,1u,2u,12u})for(bool accepted:{false,true}){
   if(ready!=0 && !accepted)continue;
   for(auto& slot:slots){at<wchar_t>(slot,0)=L'A';slot[0x3a]=0;}
   at<wchar_t>(slots[local],0)=L'B';slots[local][0x3a]=static_cast<byte>(ready);
   at<void*>(image,0xa335c8)=sys;at<void*>(sys,0x28)=player;
   is_host=host;transfer_ok=accepted;requests=lookups=0;
   validations=sends=starts=stops=disabled=blocked=0;sent_slot=-1;
   require(entry(window,-1)==0);
   const bool rejected=ready==0 && !accepted;
   require(requests==0 && lookups==local+1 && validations==(ready==0?1u:0u));
   require(sends==(rejected?0u:1u));if(sends)require(sent_slot==static_cast<int>(local));
   require(starts==(ready!=0?1u:0u) && disabled==starts);
   require(stops==(ready!=0 && !host?1u:0u));
   require(blocked==(ready==0 && accepted?1u:0u));
   for(unsigned n=0;n<8;++n)require(slots[n][0x3a]==(n==local && ready==0 && accepted?1:0));
   ++matched_cases;
  }
  for(auto& slot:slots){at<wchar_t>(slot,0)=L'A';slot[0x3a]=0;}
  if(patched)manager.remove("ready_slot");
 }
 auto cancel_spec=rf::multiplayer_connection_deadline::ready_cancel_hooks(reinterpret_cast<std::uintptr_t>(image));
 manager.install("ready_slot",spec);
 for(unsigned failure=0;failure<cancel_spec.size();++failure){
  rollback=false;try{manager.install_test_failure("ready_cancel",cancel_spec,failure);}catch(const std::runtime_error&){rollback=true;}
  require(rollback && manager.count()==1);
  for(auto& hook:cancel_spec){require(!std::memcmp(image+hook.rva,hook.expected.data(),hook.expected.size()));if(hook.original_out)require(!*hook.original_out);}
 }
 require(!std::memcmp(image+0x1c5a1f,cancel_spec[0].expected.data(),cancel_spec[0].expected.size()));
 manager.install("ready_cancel",cancel_spec);
 unsigned cancel_cases=0;
 for(unsigned local=0;local<8;++local)for(bool host:{false,true})for(unsigned ready:{0u,1u,2u,12u})for(bool live:{false,true}){
  for(auto& slot:slots){at<wchar_t>(slot,0)=L'A';slot[0x3a]=0;}
  at<wchar_t>(slots[local],0)=L'B';slots[local][0x3a]=static_cast<byte>(ready);
  at<void*>(image,0xa335c8)=sys;at<void*>(sys,0x28)=player;
  is_host=host;session_live=live;transfer_ok=true;
  requests=lookups=validations=sends=starts=stops=disabled=blocked=0;sent_slot=-1;
  {
   rf::multiplayer_connection_deadline::ReadyCancellation scope(window,live_session);
   require(entry(window,-1)==0);
  }
  const bool changed=live && ready!=0;
  require(validations==0 && blocked==0 && requests==0 && lookups==local+1);
  require(sends==(changed?1u:0u) && starts==sends && disabled==sends);
  require(stops==(changed && !host?1u:0u));if(sends)require(sent_slot==static_cast<int>(local));
  for(unsigned n=0;n<8;++n)require(slots[n][0x3a]==(n==local && !live?ready:0));
  ++cancel_cases;
 }
 unsigned resume_cases=0;
 for(bool host:{false,true})for(unsigned retire_at:{1u,2u}){
  if(host && retire_at==1)continue;
  for(auto& slot:slots){at<wchar_t>(slot,0)=L'A';slot[0x3a]=0;}
  at<wchar_t>(slots[0],0)=L'B';slots[0][0x3a]=12;
  is_host=host;session_live=true;retire_at_timer=retire_at;
  validations=sends=starts=stops=disabled=blocked=0;
  {rf::multiplayer_connection_deadline::ReadyCancellation scope(window,live_session);require(entry(window,-1)==0);}
  require(slots[0][0x3a]==0 && !session_live && sends==0 && disabled==0 && blocked==0 && validations==0);
  require(starts==(retire_at==2?1u:0u) && stops==(!host?1u:0u));++resume_cases;
 }
 retire_at_timer=0;require(resume_cases==3);
 std::printf("PASS cancellation resume: %u retirement points; no subsequent UI update or player send after timer reentry\n",resume_cases);
 require(cancel_cases==128);
 {
  using Scope=rf::multiplayer_connection_deadline::ReadyCancellation;
  require(!Scope::applies(window));
  Scope outer(window,live_session);require(Scope::applies(window));
  try{Scope nested(player,live_session);require(!Scope::applies(window) && Scope::applies(player));throw 7;}
  catch(int value){require(value==7);}
  require(Scope::applies(window) && !Scope::applies(player));
  bool invalid=false;try{Scope rejected(window,nullptr);}catch(const std::logic_error&){invalid=true;}
  require(invalid && Scope::applies(window));
  // A retired session must short-circuit before reading the captured slot address.
  session_live=false;safetyhook::Context ctx{};byte frame[0x40]{};
  at<void*>(frame,0)=window;ctx.ebp=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(frame+0x20));
  ctx.eax=1;ctx.ecx=0;ctx.eip=0;
  reinterpret_cast<safetyhook::MidHookFn>(cancel_spec[0].destination)(ctx);
  require(ctx.eip==reinterpret_cast<std::uintptr_t>(image)+0x1c5b3a);
 }
 require(!rf::multiplayer_connection_deadline::ReadyCancellation::applies(window));
 // Ordinary Ready remains a toggle even with the cancellation hook installed.
 for(auto& slot:slots){at<wchar_t>(slot,0)=L'A';slot[0x3a]=0;}
 at<wchar_t>(slots[0],0)=L'B';validations=blocked=sends=0;transfer_ok=true;
 require(entry(window,-1)==0 && slots[0][0x3a]==1 && validations==1 && blocked==1 && sends==1);
 unsigned timer_cases=0;
 auto timer_entry=reinterpret_cast<void(__thiscall*)(void*,int)>(image+0x1c31f0);
 for(unsigned scope_mode:{0u,1u,2u})for(bool host:{false,true})for(int timer_id:{0,1,2,3}){
  is_host=host;slots[0][0x3a]=11;at<int>(window,0x3418)=2;at<int>(window,0x341c)=2;
  sends=stops=countdowns=apply_enabled=start_enabled=0;
  if(scope_mode){rf::multiplayer_connection_deadline::ReadyCancellation scope(scope_mode==1?window:player,live_session);timer_entry(window,timer_id);}
  else timer_entry(window,timer_id);
  const bool suppressed=scope_mode==1 && (timer_id==0 || timer_id==2);
  require(sends==(!suppressed && timer_id==0?1u:0u));
  require(slots[0][0x3a]==(!suppressed && timer_id==0?12:11));
  require(countdowns==(!suppressed && timer_id==2 && !host?1u:0u));
  require(at<int>(window,0x3418)==(!suppressed && timer_id==2 && !host?1:2));
  require(stops==(timer_id==1 || timer_id==3?1u:0u));
  require(apply_enabled==(timer_id==1?1u:0u) && start_enabled==(timer_id==3?1u:0u));++timer_cases;
 }
 {
  using Scope=rf::multiplayer_connection_deadline::ReadyCancellation;
  Scope outer(window,live_session);Scope inner(player,live_session);
  slots[0][0x3a]=11;sends=0;timer_entry(window,0);
  require(sends==0 && slots[0][0x3a]==11 && Scope::blocks_timer(window) && Scope::blocks_timer(player));
 }
 require(!rf::multiplayer_connection_deadline::ReadyCancellation::blocks_timer(window));
 require(timer_cases==24);
 std::printf("PASS recovery timer guard: %u native timer cases; local Ready/countdown suppressed, other window and Apply/cooldown preserved\n",timer_cases);
 // Original post-service continuation and cleanup, with a native frame and
 // an explicit jump over the service call. No real service or UI is invoked.
 std::memcpy(image+0x1bc400,cancel_frame,sizeof(cancel_frame));
 for(auto r:cancel_relocs)if(r<0x1bc858)at<std::uint32_t>(image,r)+=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image)-0x400000);
 jump(image+0x1bc44a,image+0x1bc858);
 jump(image+0x630b70,reinterpret_cast<void*>(cancel_key));
 jump(image+0x1c8c40,reinterpret_cast<void*>(cancel_chat));
 jump(image+0x61cf40,reinterpret_cast<void*>(cancel_close));
 byte game[0x30]{};at<void*>(image,0x8061ec)=game;at<void*>(image,0x88cd00)=image;
 FlushInstructionCache(GetCurrentProcess(),image,0xa40000);
 auto cancel_entry=reinterpret_cast<int(__thiscall*)(void*,int)>(image+0x1bc400);
 unsigned cancel_resume_cases=0;
 for(unsigned mode:{0u,1u,2u})for(bool live:{false,true}){
  session_live=live;cancel_keys=cancel_chats=cancel_closes=0;
  at<int>(window,0x1f30)=10;at<int>(window,0x20b8)=7;
  int result;
  if(mode){rf::multiplayer_connection_deadline::ReadyCancellation scope(mode==1?window:player,live_session);result=cancel_entry(window,-1);}
  else result=cancel_entry(window,-1);
  const bool reject=mode==1 && !live;
  require(result==0 && cancel_closes==1 && cancel_keys==(reject?0u:1u) && cancel_chats==cancel_keys);
  require(at<int>(window,0x1f30)==(reject?10:-1) && at<int>(window,0x20b8)==(reject?7:0));++cancel_resume_cases;
 }
 {auto dead=reinterpret_cast<void*>(1);session_live=false;cancel_closes=0;
  rf::multiplayer_connection_deadline::ReadyCancellation scope(dead,live_session);
  require(cancel_entry(dead,-1)==0 && cancel_closes==1);++cancel_resume_cases;}
 require(cancel_resume_cases==7);
 unsigned recovery_cases=0;
 for(bool host:{false,true})for(unsigned ready:{0u,12u})for(unsigned retire:{0u,1u,2u}){
  for(auto& slot:slots){at<wchar_t>(slot,0)=L'A';slot[0x3a]=0;}
  at<wchar_t>(slots[0],0)=L'B';slots[0][0x3a]=static_cast<byte>(ready);
  is_host=host;session_live=true;retire_at_timer=retire;
  starts=stops=sends=validations=blocked=cancel_keys=cancel_chats=cancel_closes=0;
  at<int>(window,0x1f2c)=1;at<int>(window,0x1f30)=10;
  const bool recovered=rf::multiplayer_connection_deadline::recover_interrupted(window,live_session);
  require(recovered==(retire==0));
  require(at<int>(window,0x1f2c)==(recovered?0:1));
  require(validations==0 && blocked==0);
  require(!rf::multiplayer_connection_deadline::ReadyCancellation::blocks_timer(window));
  if(recovered){
   require(slots[0][0x3a]==0 && at<int>(window,0x1f30)==-1);
   require(stops==(ready && !host?3u:2u) && starts==(ready?2u:1u));
   require(sends==(ready?1u:0u) && cancel_keys==1 && cancel_closes==1);
  }else if(retire==1){require(stops==1 && starts==0 && sends==0 && cancel_keys==0 && slots[0][0x3a]==ready);}
  else if(ready){require(starts==1 && sends==0 && cancel_keys==0);}
  else {require(starts==1 && sends==0 && cancel_keys==1);}
  ++recovery_cases;
 }
 retire_at_timer=0;
 {auto dead=reinterpret_cast<void*>(1);session_live=false;
  require(!rf::multiplayer_connection_deadline::recover_interrupted(dead,live_session));
  session_live=true;rf::multiplayer_connection_deadline::ReadyCancellation scope(dead,live_session);
  require(!rf::multiplayer_connection_deadline::recover_interrupted(dead,live_session));}
 require(recovery_cases==12);
 std::printf("PASS recovery orchestration: %u host/client/Ready/retirement cases plus invalid-window and recursive-entry rejection\n",recovery_cases);
 std::printf("PASS countdown resume: %u native continuation/cleanup cases; retired session untouched, local String closed once\n",cancel_resume_cases);
 manager.remove("ready_cancel");manager.remove("ready_slot");
 for(auto& hook:cancel_spec){require(!std::memcmp(image+hook.rva,hook.expected.data(),hook.expected.size()));if(hook.original_out)require(!*hook.original_out);}
 std::printf("PASS scoped cancellation: %u original-code cases; unready unchanged, retired session unchanged, ready cancelled; ordinary toggle preserved\n",cancel_cases);
 require(cases==36 && matched_cases==160 && baseline_invalid_requests==4);
 require(!std::memcmp(image+0x1c5b0e,spec[0].expected.data(),spec[0].expected.size()));
 VirtualFree(image,0,MEM_RELEASE);
 std::printf("PASS complete original Ready routine: %u cases; %u invalid baseline requests prevented; missing local/sys, host/client, nonnegative controls preserved; rollback/removal passed\n",cases,baseline_invalid_requests);
 std::printf("PASS matched local Ready transitions: %u cases; all eight slots, host/client, Ready 0/1/2/12, transfer accept/reject; timer, settings and send effects preserved\n",matched_cases);
 std::puts("LIMIT: string, sound, hosting, validation, UI, timer and transport observers; no UI rendering, native timer scheduler or real game.");
 return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
