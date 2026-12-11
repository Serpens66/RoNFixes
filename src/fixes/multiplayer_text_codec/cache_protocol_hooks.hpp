#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_text_codec {
// Candidate only. Bind only maps produced by a successfully validated marked decoder.
void mark_native_cache_protocol(const void* map);
bool native_cache_protocol_marked(const void* map) noexcept;
std::size_t native_cache_protocol_count() noexcept;
std::vector<HookRequest> cache_protocol_hooks_at(std::uintptr_t base,void (*before_copy_publication)()=nullptr);
}
