#include "module.hpp"
namespace rf::multiplayer_session_failure {
namespace {
void finish_failed_setup(safetyhook::Context& context) {
    const auto service=*reinterpret_cast<std::uintptr_t*>(context.edi);
    auto& status=*reinterpret_cast<unsigned*>(service+0x930);
    // Native Party cleanup has finished. Match the existing authentication-failure state.
    // Keep the reusable PF handle; do not overwrite a session already stopped or established.
    if(status==1) status=0;
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t) {
    return {{"finish_failed_session_setup",0x14b0f,{0x83,0x7f,0x54,0,0x0f,0x84,0xcd,1,0,0},HookKind::mid_hook,reinterpret_cast<void*>(finish_failed_setup)}};
}
}
