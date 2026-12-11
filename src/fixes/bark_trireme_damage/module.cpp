#include "core/module.hpp"
#include "core/platform.hpp"
#include <cstddef>
#include <cstdint>

namespace rf::bark_trireme_damage {
namespace {
constexpr std::uint32_t age_prerequisite_site = 0x261a1a;
constexpr std::uint32_t game_const_pointer_rva = 0x8061e8;
constexpr std::size_t type_index_offset = 0x04;
constexpr std::size_t prerequisites_offset = 0x30;
constexpr std::size_t game_rules_offset = 0x2a;
constexpr std::size_t starting_age_offset = 0x34;
constexpr std::size_t alternate_starting_age_offset = 0x35;
constexpr std::size_t ending_age_offset = 0x36;
constexpr std::uint32_t secondary_prerequisite_slot = 1;
constexpr std::uint32_t bark = 323;
constexpr std::uint32_t trireme = 340;
constexpr std::int32_t no_prerequisite = -1;
constexpr std::int32_t art_of_war = 572;
constexpr std::int32_t selective_service = 578;
std::uintptr_t module_base;

void keep_ancient_age(safetyhook::Context& context) {
    // ObjectTypeData::get_age_slow has just queried slot ESI on object EDI and left the result in EAX.
    if (context.esi != secondary_prerequisite_slot || context.eax != selective_service) return;
    const auto type_index = *reinterpret_cast<const std::uint32_t*>(context.edi + type_index_offset);
    if (type_index != bark && type_index != trireme) return;
    const auto* prerequisites = reinterpret_cast<const std::int32_t*>(context.edi + prerequisites_offset);
    if (prerequisites[0] != no_prerequisite || prerequisites[secondary_prerequisite_slot] != art_of_war ||
        prerequisites[2] != no_prerequisite) return;

    const auto* game = *reinterpret_cast<const std::uint8_t* const*>(module_base + game_const_pointer_rva);
    if (!game || game[game_rules_offset] || game[starting_age_offset] ||
        game[alternate_starting_age_offset] || game[ending_age_offset]) return;

    // The menu reload has no configured age range. Use the XML prerequisite for
    // the age lookup and let native code resolve its age and build the matrix.
    context.eax = art_of_war;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Preserve the Bark and Trireme age during startup asset reload"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported Bark and Trireme damage build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    module_base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    return {{"bark_trireme_age_prerequisite", age_prerequisite_site,
             {0x8b, 0xd8, 0x85, 0xdb, 0x78, 0x5d}, HookKind::mid_hook,
             reinterpret_cast<void*>(keep_ancient_age)}};
}
}
