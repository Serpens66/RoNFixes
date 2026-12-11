#include "module.hpp"
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_name_slot {
namespace {
std::uintptr_t boundBase{};void* insertName{};void* resumeWriter{};
// Branch entry retains the original writer EBP and EH state36. Native insertion
// constructs its own empty string and the original map destructor owns it.
__declspec(naked) void reserve_name(){__asm {
 push 6
 mov eax,esp
 push eax
 lea ecx,[ebp-130h]
 call dword ptr [insertName]
 add esp,4
 jmp dword ptr [resumeWriter]
}}
void missing_name(safetyhook::Context& c) noexcept {
 // Repeat the guarded original comparison; never throw through a mid-hook callback.
 if(*reinterpret_cast<const unsigned*>(c.eax+4)==0)
  c.eip=reinterpret_cast<std::uintptr_t>(reserve_name);
}
}
bool supported(const BuildIdentity& i){return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1;}
std::vector<HookRequest> hooks_at(std::uintptr_t b){
 if(!b)throw std::invalid_argument("missing name-slot module");
 if(boundBase&&boundBase!=b)throw std::logic_error("name-slot module already bound");
 unsigned char comparison[]={0x83,0x78,0x04,0x00};
 const unsigned char resume[]={0x6a,0x78,0xe8,0xbe,0x7c,0x05,0};
 if(std::memcmp(reinterpret_cast<void*>(b+0x2eafe),comparison,sizeof comparison)||
    std::memcmp(reinterpret_cast<void*>(b+0x2ec31),resume,sizeof resume))
  throw std::runtime_error("name-slot writer contract differs");
 boundBase=b;insertName=reinterpret_cast<void*>(b+0x30690);resumeWriter=reinterpret_cast<void*>(b+0x2ec31);
 return {{"public_reserved_name_slot",0x2eb02,{0x0f,0x84,0x29,0x01,0,0},HookKind::mid_hook,reinterpret_cast<void*>(missing_name)}};
}
}
