#include "module.hpp"
#include <stdexcept>
namespace rf::multiplayer_lock_order {
namespace {
std::uintptr_t proxy_base{};
void enqueue(safetyhook::Context& context) {
    // A cached equal lock cannot cancel an older queued opposite request.
    // Retain native validation and submit through the SDK's per-lobby queue.
    context.eip=static_cast<std::uint32_t>(proxy_base+0x35c90);
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    if(!base)throw std::logic_error("Missing lock-order proxy base");
    proxy_base=base;
    return {{"lock_order_enqueue",0x35c74,{0x8b,0x45,0xe0,0x3b,0x45,0xe4},HookKind::mid_hook,reinterpret_cast<void*>(enqueue)}};
}
}
