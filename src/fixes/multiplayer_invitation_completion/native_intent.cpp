#include "native_intent.hpp"
#include <stdexcept>
namespace rf::multiplayer_invitation_completion {
namespace {
std::uintptr_t moduleBase{};
void defer_clear(safetyhook::Context& c){c.eip=moduleBase+0x378eb;}
void host_checked(safetyhook::Context& c){
 // Preserve vanilla owner-only semantics. Only a missing self-member is deferred.
 if((c.eax&0xff)==0)*reinterpret_cast<unsigned char*>(c.edi+0x499)=0;
}
void consume(safetyhook::Context& c){
 // Host and self-member are now confirmed; no allocation has occurred yet.
 *reinterpret_cast<unsigned char*>(c.edi+0x499)=0;
}
void cleared(safetyhook::Context& c){
 // Game branch only, after cache and invitation-string reset returned normally.
 *reinterpret_cast<unsigned char*>(c.esi+0x499)=0;
}
}
std::vector<HookRequest> intent_hooks_at(std::uintptr_t base){
 if(!base)throw std::invalid_argument("missing invitation module");
 if(moduleBase&&moduleBase!=base)throw std::logic_error("invitation intent already bound");
 moduleBase=base;
 return {
 {"invitation_defer_early_clear",0x378e4,{0xc6,0x87,0x99,0x04,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(defer_clear)},
 {"invitation_owner_checked",0x37914,{0x83,0xc4,0x10,0x84,0xc0},HookKind::mid_hook,reinterpret_cast<void*>(host_checked)},
 {"invitation_consume_valid_intent",0x379d4,{0x89,0x7d,0xcc,0x89,0x45,0xec},HookKind::mid_hook,reinterpret_cast<void*>(consume)},
 {"invitation_clear_game_intent",0x3734e,{0xc7,0x86,0x74,0x04,0,0,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(cleared)}
 };
}
}
