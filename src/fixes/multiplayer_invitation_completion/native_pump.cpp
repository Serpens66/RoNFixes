#include "native_pump.hpp"
#include <intrin.h>
namespace rf::multiplayer_invitation_completion {
namespace {
std::uintptr_t moduleBase{};Observer* target{};
void before_invitation(safetyhook::Context& c){
 alignas(16) unsigned char floating[512];const auto error=GetLastError();_fxsave(floating);
 // Native pump has finished its batch and timeouts; ESI is the live proxy.
 target->discard_retired();target->rearm(c.esi);
 SetLastError(error);_fxrstor(floating);
}
}
std::vector<HookRequest> pump_hooks_at(std::uintptr_t base,Observer* observer){
 if(!base||!observer)throw std::invalid_argument("missing invitation pump environment");
 if(moduleBase&&(moduleBase!=base||target!=observer))throw std::logic_error("invitation pump already bound");
 moduleBase=base;target=observer;
 return {{"invitation_before_native_tick",0x31e97,{0xe8,0xe4,0x59,0,0},HookKind::mid_hook,reinterpret_cast<void*>(before_invitation)}};
}
}
