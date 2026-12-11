#include "core/module.hpp"
#include <cstddef>
#include <cstdint>

namespace rf::object_mask_damage {
namespace {
constexpr std::uint32_t append_separator_site = 0x182b6f;

// Read-only String argument for the native String::operator+=(const String&).
struct LiteralString {
    const wchar_t* text;
    std::uint16_t constant_length;
    std::uint16_t offset;
    std::uint16_t current_length;
    std::uint8_t flags;
    std::uint8_t module_id;
    std::uint32_t hash;
    std::uint32_t insensitive_hash;
};
static_assert(sizeof(wchar_t) == 2 && sizeof(LiteralString) == 20);
static_assert(offsetof(LiteralString, text) == 0 && offsetof(LiteralString, offset) == 6);
static_assert(offsetof(LiteralString, current_length) == 8 && offsetof(LiteralString, flags) == 10);
constexpr std::uint8_t literal_storage = 1;
// The displaced append call borrows this immutable view and copies its text.
constexpr LiteralString separator{L" ", 1, 0, 1, literal_storage, 0, 0, 0};

void supply_missing_separator(safetyhook::Context& context) {
    // EAX is the XML separator just before push eax. Keep an existing value.
    const auto length = *reinterpret_cast<const std::uint16_t*>(context.eax + offsetof(LiteralString, current_length));
    if (length == 0) context.eax = reinterpret_cast<std::uintptr_t>(&separator);
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Restore the object mask balance key separator"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported object mask damage build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return {{"balance_object_mask_separator", append_separator_site,
             {0x50, 0xe8, 0xcb, 0xa8, 0x49, 0x00}, HookKind::mid_hook,
             reinterpret_cast<void*>(supply_missing_separator)}};
}
}
