#include "core/module.hpp"
#include "core/platform.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace rf::bark_trireme_damage {
namespace {
constexpr std::uint32_t age_prerequisite_site = 0x261a1a;
constexpr std::uint32_t load_save_site = 0x1a6e30;
constexpr std::uint32_t matrix_rva = 0x812bf4;
constexpr std::size_t matrix_size = 493 * 493 * sizeof(std::int16_t);
constexpr std::uint32_t mod_path_rva = 0xab4aac;
constexpr std::size_t string_length_offset = 8;
constexpr std::size_t game_mode_offset = 0x820;
constexpr std::uint8_t replay_mode = 0x10;
constexpr std::string_view clean_matrix_sha256 = "501b47edc9f05f1c1be46d9a7a54984f43fc6dff2a909f4f5174415fe537c79d";
constexpr std::string_view affected_matrix_sha256 = "a1c71142048ad82bc916508a15198ae33e5e280e52a24a0e77214f7a7b0e6f81";
constexpr std::uint32_t game_const_pointer_rva = 0x8061e8;
constexpr std::uint32_t game_pointer_rva = 0x8061ec;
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
using LoadSave = int (__thiscall *)(void*, void*);
void* original_load_save;

bool base_game_save() {
    const auto* game = *reinterpret_cast<const std::uint8_t* const*>(module_base + game_const_pointer_rva);
    const auto mod_path_length = *reinterpret_cast<const std::uint16_t*>(module_base + mod_path_rva + string_length_offset);
    return game && !(game[game_mode_offset] & replay_mode) && mod_path_length == 0;
}

int __fastcall load_save(void* loader, void*, void* file) {
    const std::span matrix(reinterpret_cast<std::uint8_t*>(module_base + matrix_rva), matrix_size);
    std::vector<std::uint8_t> clean_matrix;
    const DWORD before_load_error = GetLastError();
    try {
        // Take the reference from the current game. Other balance tables can be intentional.
        if (base_game_save() && sha256(matrix) == clean_matrix_sha256) {
            clean_matrix.assign(matrix.begin(), matrix.end());
        }
    } catch (...) {
        runtime_event("bark_trireme_damage: unable to inspect the matrix before loading");
    }
    SetLastError(before_load_error);

    const int result = reinterpret_cast<LoadSave>(original_load_save)(loader, file);
    if (result != 0 || clean_matrix.empty()) return result;

    const DWORD after_load_error = GetLastError();
    try {
        if (base_game_save() && sha256(matrix) == affected_matrix_sha256) {
            std::memcpy(matrix.data(), clean_matrix.data(), matrix.size());
            runtime_event("bark_trireme_damage: repaired the known legacy vanilla save matrix");
        }
    } catch (...) {
        runtime_event("bark_trireme_damage: unable to inspect the loaded matrix");
    }
    SetLastError(after_load_error);
    return result;
}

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
    std::vector<std::uint8_t> load_save_bytes{0x55, 0x8b, 0xec, 0x51, 0xa1, 0, 0, 0, 0};
    // The PE loader relocates the GameAccess::game operand at rise+0x1A6E35.
    const auto game_pointer_address = static_cast<std::uint32_t>(module_base + game_pointer_rva);
    std::memcpy(load_save_bytes.data() + 5, &game_pointer_address, sizeof game_pointer_address);
    return {{"bark_trireme_age_prerequisite", age_prerequisite_site,
             {0x8b, 0xd8, 0x85, 0xdb, 0x78, 0x5d}, HookKind::mid_hook,
             reinterpret_cast<void*>(keep_ancient_age)},
            {"bark_trireme_legacy_save_matrix", load_save_site,
             std::move(load_save_bytes), HookKind::inline_hook,
             reinterpret_cast<void*>(load_save), &original_load_save}};
}
}
