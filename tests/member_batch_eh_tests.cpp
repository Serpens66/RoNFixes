#include "core/module.hpp"
#include <windows.h>
namespace rf::multiplayer_member_batch { std::vector<rf::HookRequest> hooks_at(std::uintptr_t); }
#include <array>
#include <cstring>
#include <iostream>
#include <cstdint>
#include <vector>
#include "member_batch_eh_fixture.hpp"
extern "C" void __cdecl __CxxFrameHandler3();
extern "C" { std::uintptr_t rf_member_test_original_handler; void rf_member_test_handler(); }
unsigned throw_stage,throw_index,map_cleanup; std::uintptr_t member_entry,exit_entry; unsigned cookie=0x519fc287;
struct Member { unsigned id; unsigned rest[4]; };
struct Event { unsigned type; void* lobby; unsigned flags; unsigned properties[4]; unsigned count; Member* members; };
static_assert(sizeof(Event)==0x24 && offsetof(Event,count)==0x1c && sizeof(Member)==0x14);
unsigned fetched,added,destroyed,continued; unsigned* ownership_state; unsigned observed[8]; bool bad; int manager,lobby;
void* __fastcall get_member(void* self,void*,void* output,void* handle,Member* member) {
 if(*ownership_state!=1)bad=true;
 if(self!=&manager || handle!=&lobby || fetched>=8) bad=true;
 if(throw_stage==1 && fetched==throw_index)throw 71;
 observed[fetched++]=member->id; *static_cast<unsigned*>(output)=member->id; return output;
}
void __fastcall add_member(void* self,void*,void* value) {
 if(*ownership_state!=2)bad=true;
 if(throw_stage==2 && added==throw_index)throw 72;
 if(self!=&lobby || *static_cast<unsigned*>(value)!=observed[added]) bad=true; ++added;
}
void __fastcall destroy_member(void*,void*) {if(*ownership_state!=1)bad=true; ++destroyed;}
void __cdecl after_members() {++continued;}

void __fastcall clear_map(void*,void*) {++map_cleanup;}
__declspec(naked) void check_cookie() {__asm {cmp ecx,cookie
 jne invalid_cookie
 ret
 invalid_cookie:
 int 3
 ret
}}
__declspec(naked) void setup_frame() {__asm {
 mov esi,[ebp+8]
 lea edi,lobby
 lea eax,[ebp-4]
 mov ownership_state,eax
 mov dword ptr [ebp-4],1
 jmp dword ptr [member_entry]
}}
__declspec(naked) void leave_frame() {__asm {
 inc continued
 mov dword ptr [ebp-4],-1
 jmp dword ptr [exit_entry]
}}
int main() {
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));if(!base)return 2;
 for(const auto& s:eh_segments)memcpy(base+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:eh_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 // Windows must enter through the fixture image SafeSEH table; then execute the copied original handler.
 rf_member_test_original_handler=reinterpret_cast<std::uintptr_t>(base+0x88c54);
 *reinterpret_cast<void**>(base+0xe916)=reinterpret_cast<void*>(rf_member_test_handler);
 auto transfer=[&](unsigned rva,void* dest) {auto at=base+rva;*at=0xe9;auto rel=std::uint32_t(reinterpret_cast<std::uintptr_t>(dest)-reinterpret_cast<std::uintptr_t>(at+5));memcpy(at+1,&rel,4);};
 transfer(0xe945,reinterpret_cast<void*>(setup_frame));transfer(0xea8e,reinterpret_cast<void*>(leave_frame));
 transfer(0xd450,reinterpret_cast<void*>(get_member));transfer(0x5050,reinterpret_cast<void*>(add_member));
 transfer(0x6110,reinterpret_cast<void*>(destroy_member));transfer(0x6280,reinterpret_cast<void*>(clear_map));
 transfer(0x86488,reinterpret_cast<void*>(check_cookie));
 *reinterpret_cast<unsigned*>(base+0xb2024)=cookie;
 *reinterpret_cast<void**>(base+0x9821c)=reinterpret_cast<void*>(__CxxFrameHandler3);
 const unsigned char handler_jump[]={0xff,0x25,0,0,0,0};memcpy(base+0x8789f,handler_jump,6);
 *reinterpret_cast<std::uintptr_t*>(base+0x878a1)=reinterpret_cast<std::uintptr_t>(base+0x9821c);
 member_entry=reinterpret_cast<std::uintptr_t>(base+0xea55);exit_entry=reinterpret_cast<std::uintptr_t>(base+0xedec);
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 rf::HookManager hooks(base,0x100000);auto requests=rf::multiplayer_member_batch::hooks_at(reinterpret_cast<std::uintptr_t>(base));
 unsigned cases=0;
 for(unsigned pass=0;pass<2;++pass) {
  if(pass)hooks.install("member_batch",requests);
  for(unsigned stage=1;stage<=2;++stage)for(unsigned index=0;index<8;++index) {
   std::array<Member,8> members{};for(unsigned i=0;i<8;++i)members[i].id=i+1;
   Event e{7,&lobby,0,{0,0,0,0},8,members.data()};auto before=e;
   fetched=added=destroyed=continued=map_cleanup=0;bad=false;throw_stage=stage;throw_index=index;
   int caught=0;
   try {reinterpret_cast<void(__fastcall*)(void*,void*,Event*)>(base+0xe910)(&manager,nullptr,&e);}catch(int value){caught=value;}
   bool expected=pass || index==0;
   if(expected) {
    unsigned constructed=index+(stage==2?1u:0u);
    if(caught!=int(70+stage) || fetched!=constructed || added!=index || destroyed!=constructed || map_cleanup!=2 || continued)return 3;
   } else if(caught || fetched!=1 || added!=1 || destroyed!=1 || map_cleanup || continued!=1)return 4;
   if(bad || memcmp(&before,&e,sizeof(e)))return 5;
   ++cases;
  }
 }
 hooks.remove("member_batch");VirtualFree(base,0,MEM_RELEASE);
 std::cout<<"Original EH frame and real hook: "<<cases<<" throw-position cases passed; member ownership cleanup exact; both parent maps unwound.\n";
 return 0;
}
