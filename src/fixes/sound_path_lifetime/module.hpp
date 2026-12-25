#pragma once
#include "core/module.hpp"
#include <cstdint>

namespace rf::sound_path_lifetime {
bool supported(const BuildIdentity&) noexcept;   // the original dssl.dll
std::vector<HookRequest> requests();             // hooks inside dssl.dll
std::vector<HookRequest> loader_requests(std::uintptr_t base, void* loaded, void* closing);
}
