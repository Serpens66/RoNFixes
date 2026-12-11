#include "module.hpp"
#include "contract.hpp"
namespace rf::multiplayer_join_failure {
namespace {
std::uintptr_t epilog;
void finish_failed_join(safetyhook::Context& c) {
    // Both error strings have been destroyed. No success-path shared_ptr exists yet.
    if(!*reinterpret_cast<const unsigned char*>(c.ebp+8)) c.eip=epilog;
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    verify_contract(base);
    epilog=base+0x17fab;
    return {{"return_after_failed_party_join",0x17ee0,{0x8d,0x8f,0x68,0x03,0,0},HookKind::mid_hook,reinterpret_cast<void*>(finish_failed_join)}};
}
}
