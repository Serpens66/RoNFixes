#include "routing.hpp"
#include "routing_contract.hpp"
#include <windows.h>
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_mod_description {
namespace {
void private_mod_description(safetyhook::Context& c) {
    // ESI is the current map node. Preserve the native classification for every other key.
    const auto key=c.esi+8;
    const auto size=*reinterpret_cast<const unsigned*>(key+16);
    const auto capacity=*reinterpret_cast<const unsigned*>(key+20);
    if(size!=8 || capacity<8) return;
    const auto text=*reinterpret_cast<const wchar_t* const*>(key);
    if(std::memcmp(text,L"mod_desc",8*sizeof(wchar_t))==0)
        c.eax=(c.eax&~0xffu)|1u;
}
}
std::vector<HookRequest> proxy_hooks_at(std::uintptr_t base) {
    if(std::memcmp(reinterpret_cast<const void*>(base+0xcda2),routing_contract,sizeof(routing_contract)))
        throw std::runtime_error("Mod-description private routing contract differs");
    return {{"private_mod_description",0xcda7,{0x84,0xc0,0x75,0x1d,0x38,0x85,0x67,0xff,0xff,0xff},
             HookKind::mid_hook,reinterpret_cast<void*>(private_mod_description)}};
}
}
