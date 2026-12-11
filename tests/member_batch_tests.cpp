#include "core/module.hpp"
#include <windows.h>
namespace rf::multiplayer_member_batch { std::vector<rf::HookRequest> hooks_at(std::uintptr_t); }
#include <array>
#include <cstring>
#include <iostream>
#include <cstdint>
struct Member { unsigned id; unsigned rest[4]; };
struct Event { unsigned type; void* lobby; unsigned flags; unsigned properties[4]; unsigned count; Member* members; };
static_assert(sizeof(Event)==0x24 && offsetof(Event,count)==0x1c && sizeof(Member)==0x14);
unsigned fetched,added,destroyed,continued; unsigned private_diff,search_diff,resets,elo_calls,expected_visits; std::uintptr_t postprocess; unsigned* ownership_state; unsigned observed[8]; bool bad; int manager,lobby;
void* __fastcall get_member(void* self,void*,void* output,void* handle,Member* member) {
 if(*ownership_state!=1)bad=true;
 if(self!=&manager || handle!=&lobby || fetched>=8) bad=true;
 observed[fetched++]=member->id; *static_cast<unsigned*>(output)=member->id; return output;
}
void __fastcall add_member(void* self,void*,void* value) {
 if(*ownership_state!=2)bad=true;
 if(self!=&lobby || *static_cast<unsigned*>(value)!=observed[added]) bad=true; ++added;
}
void __fastcall destroy_member(void*,void*) {if(*ownership_state!=1)bad=true; ++destroyed;}
void __cdecl after_members() {
 if(added!=expected_visits || resets!=unsigned(private_diff || search_diff) || elo_calls!=1)bad=true;
 ++continued;
}
void __fastcall reset_ready(void* self,void*) {
 if(self!=&lobby || added!=expected_visits || destroyed!=expected_visits || elo_calls || resets)bad=true;
 ++resets;
}
void __fastcall update_elo(void* self,void*) {
 if(self!=&lobby || added!=expected_visits || destroyed!=expected_visits || resets!=unsigned(private_diff || search_diff))bad=true;
 ++elo_calls;
}
// Only supply the results of the two attribute-difference calculations; execute the original dispatch.
__declspec(naked) void prepare_postprocess() { __asm {
 mov eax,private_diff
 mov [ebp-4ch],eax
 mov eax,search_diff
 mov [ebp-2ch],eax
 jmp dword ptr [postprocess]
}}

// Supply only the audited register/frame contract to the unmodified selection block.
__declspec(naked) void __cdecl invoke(void* code,Event* event,void* mgr,void* target) {
 __asm {
  push ebp
  mov ebp,esp
  sub esp,1c8h
  lea eax,[ebp-4]
  mov ownership_state,eax
  mov dword ptr [ebp-4],1
  push esi
  push edi
  push ebx
  mov ebx,12345678h
  mov eax,[ebp+10h]
  mov [ebp-98h],eax
  mov esi,[ebp+0ch]
  mov edi,[ebp+14h]
  call dword ptr [ebp+8]
  cmp ebx,12345678h
  jne changed
  cmp esi,[ebp+0ch]
  jne changed
  cmp edi,[ebp+14h]
  je unchanged
 changed:
  mov byte ptr [bad],1
 unchanged:
  pop ebx
  pop edi
  pop esi
  mov esp,ebp
  pop ebp
  ret
 }
}
int main() {
#include "member-batch-original.inc"

 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
 if(!base)return 2;
 auto code=base+0xea55; memcpy(code,original,sizeof(original));
 auto transfer=[&](unsigned rva,void* dest,unsigned char op) {auto at=base+rva;*at=op;auto rel=std::uint32_t(reinterpret_cast<std::uintptr_t>(dest)-reinterpret_cast<std::uintptr_t>(at+5));memcpy(at+1,&rel,4);};
 transfer(0xd450,reinterpret_cast<void*>(get_member),0xe9);
 transfer(0x5050,reinterpret_cast<void*>(add_member),0xe9);
 transfer(0x6110,reinterpret_cast<void*>(destroy_member),0xe9);
#include "member-batch-postprocess-original.inc"
 memcpy(base+0xeda2,original_postprocess,sizeof(original_postprocess));
 postprocess=reinterpret_cast<std::uintptr_t>(base+0xeda2);
 transfer(0xea8e,reinterpret_cast<void*>(prepare_postprocess),0xe9);
 transfer(0x58a0,reinterpret_cast<void*>(reset_ready),0xe9);
 transfer(0x5bc0,reinterpret_cast<void*>(update_elo),0xe9);
 transfer(0xedc0,reinterpret_cast<void*>(after_members),0xe8);base[0xedc5]=0xc3;
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);
 rf::HookManager hooks(base,0x100000);
 auto requests=rf::multiplayer_member_batch::hooks_at(reinterpret_cast<std::uintptr_t>(base));
 code[0x38]^=1;bool rejected=false;
 try{hooks.install("tampered",requests);}catch(const std::exception&){rejected=true;}
 code[0x38]^=1;if(!rejected || hooks.count())return 6;
 unsigned cases=0;
 for(unsigned pass=0;pass<2;++pass) {
  if(pass)hooks.install("member_batch",requests);
  unsigned missing=0;
  for(unsigned diff=0;diff<4;++diff)for(unsigned rotation=0;rotation<8;++rotation)for(unsigned count=0;count<=8;++count) {
   std::array<Member,8> members{};for(unsigned i=0;i<8;++i)members[i].id=(i+rotation)%8+1;
   Event e{7,&lobby,0,{0,0,0,0},count,count?members.data():nullptr};auto before=e;auto members_before=members;
   private_diff=diff&1;search_diff=(diff>>1)&1;resets=elo_calls=0;
   expected_visits=pass?count:(count?1:0);
   fetched=added=destroyed=continued=0;bad=false;
   invoke(code,&e,&manager,&lobby);
   unsigned expected=pass?count:(count?1:0);
   if(bad || fetched!=expected || added!=expected || destroyed!=expected || continued!=1 || memcmp(&e,&before,sizeof(e)) || memcmp(members.data(),members_before.data(),sizeof(members)))return 4;
   for(unsigned i=0;i<expected;++i)if(observed[i]!=members[i].id)return 7;
   missing+=count-expected;++cases;
  }
  if(missing!=(pass?0u:896u))return 5;
  std::cout<<(pass?"Hook":"Original")<<": omitted visits="<<missing<<"; continuation once, input and nonvolatile registers preserved\n";
 }
 hooks.remove("member_batch");if(hooks.count() || memcmp(code,original,sizeof(original)))return 8;
 VirtualFree(base,0,MEM_RELEASE);
 std::cout<<"Native block/real hook cases="<<cases<<"; SDK/cache calls stubbed, original settings-difference branch executed; ResetReady/ELO effects recorded by stubs.\n";
 return cases==576?0:9;
}
