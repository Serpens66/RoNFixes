#include "module.hpp"
#include <cstdint>

namespace rf::multiplayer_pump_counter {
namespace {
constexpr std::uint32_t process_all_rva = 0x551300;
constexpr std::uint32_t recursion_depth_rva = 0xae12e0;
using ProcessAll = void(__thiscall*)(void*);
void* original_process_all;
std::int32_t* recursion_depth;

void __fastcall process_all(void* daemon, void*) {
    const auto previous_depth = *recursion_depth;
    try {
        reinterpret_cast<ProcessAll>(original_process_all)(daemon);
    } catch (...) {
        // Native normal paths already balance their entry. Restore this call's depth
        // only on exceptional exit, including nested calls and early decrement.
        *recursion_depth = previous_depth;
        throw;
    }
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Restore network recursion depth on exception"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported network pump build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    recursion_depth = reinterpret_cast<std::int32_t*>(base + recursion_depth_rva);
    return {{"network_pump_exception_depth", process_all_rva,
             {0x55, 0x8b, 0xec, 0x6a, 0xff}, HookKind::inline_hook,
             reinterpret_cast<void*>(process_all), &original_process_all}};
}
}
