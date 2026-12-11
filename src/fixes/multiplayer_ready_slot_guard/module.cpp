#include "module.hpp"
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_ready_slot_guard {
namespace {
std::uintptr_t executable_base;
void missing_slot(safetyhook::Context& context) {
    int control;
    std::memcpy(&control,reinterpret_cast<const void*>(context.ebp+8),sizeof(control));
    // Negative IDs request the local player's Ready control. With no matching
    // roster entry, they must never become indices into the settings controls.
    if(control<0)context.eip=static_cast<std::uint32_t>(executable_base+0x1c5b3a);
}
}
std::vector<HookRequest> hooks(std::uintptr_t executable) {
    if(!executable)throw std::logic_error("Missing Ready guard executable base");
    executable_base=executable;
    return {{"ready_missing_local_slot",0x1c5b0e,{0x8b,0x06,0x8b,0xce,0x8b,0x40,0x10},HookKind::mid_hook,reinterpret_cast<void*>(missing_slot)}};
}
}
