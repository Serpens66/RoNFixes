#pragma once
#include "core/module.hpp"

namespace rf::input {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> shift_click_hooks(const BuildIdentity& identity);
std::vector<HookRequest> right_click_hooks(const BuildIdentity& identity);
std::vector<HookRequest> drag_distance_hooks(const BuildIdentity& identity);

#ifdef RONFIXES_TESTING
void bind_test_input(std::uintptr_t base, bool shift_down, bool audited_graphics) noexcept;
#endif
}
