#include "core/module.hpp"
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace rf::multiplayer_apply {
namespace {
constexpr std::uint32_t apply_branch_rva = 0x1ae888;
constexpr std::uint32_t apply_epilogue_rva = 0x1ae8de;
constexpr std::size_t pending_edits_offset = 0x33ac;
constexpr std::size_t pending_edit_slots = 9;
std::uintptr_t module_base;

void preserve_pending(safetyhook::Context& context) {
    // ESI holds the setup window. The native helper has already cleared one edit slot.
    const auto* flags = reinterpret_cast<const std::uint8_t*>(context.esi + pending_edits_offset);
    for (std::size_t slot = 0; slot < pending_edit_slots; ++slot) {
        if (flags[slot] != 0) {
            context.eip = module_base + apply_epilogue_rva;
            return;
        }
    }
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Audited pending-edit OR condition"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported apply-fix build"};
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    constexpr std::uint8_t epilogue[]{0x5e, 0x5d, 0xc2, 0x04, 0x00};
    if (std::memcmp(reinterpret_cast<const void*>(base + apply_epilogue_rva), epilogue, sizeof(epilogue))) {
        throw std::runtime_error("Apply helper epilogue differs");
    }
    module_base = base;
    return {{"preserve_pending_apply", apply_branch_rva,
             {0x8d, 0x48, 0x08, 0x3b, 0xc1, 0x74, 0x16}, HookKind::mid_hook,
             reinterpret_cast<void*>(preserve_pending)}};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}
}
