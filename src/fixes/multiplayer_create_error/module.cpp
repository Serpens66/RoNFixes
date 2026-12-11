#include "module.hpp"
namespace rf::multiplayer_create_error {
namespace {
std::uintptr_t module_base;
safetyhook::MidHookFn observe;
void show_completed_failure(safetyhook::Context& context) {
    if(observe) observe(context); // Preserve diagnostics before changing the continuation.
    // An early modal exit is not a completed service failure. State 4 is set by its callback.
    if(!*reinterpret_cast<const unsigned char*>(context.edi+8)
        && *reinterpret_cast<const unsigned*>(context.ebp-0x10)==4)
        context.eip=module_base+0x55f1a6;
    // Reuse the native localized popup and its existing failure cleanup/EH path.
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t base,safetyhook::MidHookFn observer) {
    module_base=base;observe=observer;
    return {{"report_completed_create_failure",0x55f031,{0x80,0x7f,0x08,0,0x0f,0x84,0x91,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(show_completed_failure)}};
}
}
