#include "core/module.hpp"
#include "game/ee2024/mod_description.hpp"
#include <windows.h>
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_mod_description {
namespace {
void use_field_capacity(safetyhook::Context& context) {
    // All four hooks run immediately after the native push of cbMultiByte.
    // Change the argument before conversion; retain the original conversion and destination.
    *reinterpret_cast<std::uint32_t*>(context.esp)=512;
}
}
ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok,"512-byte mod/scenario description receive buffers"}
        : ModuleCheck{Status::unsupported_build,"Unsupported mod-description build"};
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    auto expected=ee2024::mod_description_bytes;
    const auto api_slot=base+0x88dc5c;
    std::memcpy(expected.data()+9,&api_slot,4); // PE relocation of the original API pointer slot.
    if(std::memcmp(reinterpret_cast<const void*>(base+ee2024::mod_description_branch),expected.data(),expected.size()))
        throw std::runtime_error("Mod-description conversion contract differs");
    expected=ee2024::scenario_description_bytes;
    std::memcpy(expected.data()+9,&api_slot,4);
    if(std::memcmp(reinterpret_cast<const void*>(base+ee2024::scenario_description_branch),expected.data(),expected.size()))
        throw std::runtime_error("Scenario-description conversion contract differs");
    return {
        {"scenario_description_current_capacity",0x563983,{0x05,0xea,0x02,0,0},HookKind::mid_hook,reinterpret_cast<void*>(use_field_capacity)},
        {"scenario_description_previous_capacity",0x5639b1,{0x50,0x6a,0xff,0x51,0x6a,0x00},HookKind::mid_hook,reinterpret_cast<void*>(use_field_capacity)},
        {"mod_description_current_capacity",0x5638a3,{0x05,0x9e,0x05,0,0},HookKind::mid_hook,reinterpret_cast<void*>(use_field_capacity)},
        {"mod_description_previous_capacity",0x5638d1,{0x50,0x6a,0xff,0x51,0x6a,0x00},HookKind::mid_hook,reinterpret_cast<void*>(use_field_capacity)}
    };
}
std::vector<HookRequest> hooks(const BuildIdentity&) { return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr))); }
}
