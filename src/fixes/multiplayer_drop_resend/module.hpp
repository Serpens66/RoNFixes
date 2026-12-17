#pragma once
#include "core/module.hpp"
#include <RoNFixes/hook_groups.h>
#include <cstdint>
#include <optional>
#include <span>

namespace rf::multiplayer_drop_resend {
// Native CommandPackage layout (EE 2024): stamp +0, play +4, valid +8, size +0x10 (short), data +0x12.
inline constexpr std::size_t package_bytes = 0x218;
inline constexpr std::size_t payload_bytes = package_bytes - 0x12;

// The wire encoding of CommandPackage::send: 16-bit words XOR key, an odd last byte unchanged.
// The operation is its own inverse.
void apply_wire_key(std::span<std::uint8_t> payload, std::uint16_t key);

ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
// No value means the running host does not export the shared service.
std::optional<std::uint32_t> subscribe_shared(const RoNFixesPluginHostV1& api, std::uintptr_t base, RONModBaseHookConflictV1* conflict);

// Testing seams: the two hook bodies on explicit packages.
void remember_for_testing(const std::uint8_t* package);
const std::uint8_t* prepare_for_testing(const std::uint8_t* package, std::uint16_t key);
void forget_all_for_testing();
}
