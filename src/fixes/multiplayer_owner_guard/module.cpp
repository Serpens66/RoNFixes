#include "module.hpp"
namespace rf::multiplayer_owner_guard {
namespace {
std::uintptr_t module_base;
void skip_absent_owner(safetyhook::Context& context) {
    // PFLobbyGetOwner may succeed with a null owner during ownership changes.
    // Use the existing no-refresh continuation before constructing the temporary string.
    if(!*reinterpret_cast<const std::uintptr_t*>(context.ebp-0x9c))
        context.eip=module_base+0xed5e;
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    module_base=base;
    return {{"skip_absent_lobby_owner",0xeca8,{0x8b,0x85,0x64,0xff,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(skip_absent_owner)}};
}
}
