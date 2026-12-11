#include "module.hpp"
#include <cstring>
namespace rf::multiplayer_member_removed {
namespace {
std::uintptr_t module_base;
struct Key {const char* id;const char* type;};
void select_member(safetyhook::Context& ctx) {
    const auto& member=*reinterpret_cast<const Key*>(ctx.esi);
    const auto& local=*reinterpret_cast<const Key*>(ctx.ecx+0x478);
    // SDK state changes own a copy of both strings, so addresses cannot identify self.
    const bool self=member.id && member.type && local.id && local.type
        && std::strcmp(member.id,local.id)==0 && std::strcmp(member.type,local.type)==0;
    // Keep native cleanup/removal outside this callback, including their exception paths.
    ctx.eip=module_base+(self?0x38ee5:0x38ef0);
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    module_base=base;
    return {{"member_removed_entity_identity",0x38edd,{0x3b,0x81,0x78,0x04,0,0,0x75,0x0b},HookKind::mid_hook,reinterpret_cast<void*>(select_member)}};
}
}
