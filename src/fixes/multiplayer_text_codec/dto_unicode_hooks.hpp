#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_text_codec {
// Candidate only: requires validated cache-protocol ownership tracking.
std::vector<HookRequest> dto_unicode_hooks_at(std::uintptr_t base);
}
