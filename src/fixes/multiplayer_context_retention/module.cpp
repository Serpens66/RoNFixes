#include "module.hpp"
namespace rf::multiplayer_context_retention {
namespace {
std::uintptr_t after_delete;
void reserve_expired_context(safetyhook::Context& context) {
    // The native timeout visitor and function destructor already ran. Keep only the
    // 56-byte allocation reserved: SDK responses still carry its opaque address.
    // Reclaim at process exit; StopSession alone does not prove SDK quiescence.
    context.eip=after_delete;
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    after_delete=base+0x39309;
    return {{"reserve_timed_out_context_address",0x39304,{0xe8,0xbd,0xd1,0x04,0x00},HookKind::mid_hook,reinterpret_cast<void*>(reserve_expired_context)}};
}
}
