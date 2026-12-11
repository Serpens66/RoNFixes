#pragma once
#include "core/module.hpp"
#include "recovery.hpp"

namespace rf::terrain_vertex_growth {
bool is_graphics(const BuildIdentity& identity) noexcept;
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
#ifdef RONFIXES_TESTING
void test_environment(Device* device, std::uint64_t (*clock)() noexcept);
#endif
}
