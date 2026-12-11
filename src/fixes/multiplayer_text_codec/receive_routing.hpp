#pragma once
#include "receiver_hooks.hpp"
namespace rf::multiplayer_text_codec {
// Candidate only: requires protocol ownership and DTO hooks. Includes the shared
// receiver-array/move group; do not also install that group separately.
std::vector<HookRequest> routed_receiver_hooks_at(std::uintptr_t base);
}
