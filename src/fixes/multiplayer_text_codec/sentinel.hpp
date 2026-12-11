#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_text_codec {
bool sentinel_supported(const BuildIdentity&);
std::vector<HookRequest> sentinel_hooks_at(std::uintptr_t base);
}
