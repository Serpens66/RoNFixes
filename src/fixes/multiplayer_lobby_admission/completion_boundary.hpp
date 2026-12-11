#pragma once
#include "cache_boundary.hpp"
#include "join_bindings.hpp"
namespace rf::multiplayer_lobby_admission {
// Borrowed only during the handler call. The detached dispatcher context still
// owns nested_callback; SDK event strings remain owned by the current batch.
struct JoinCacheFailure {
    void* nested_callback;
    std::uintptr_t proxy;
    JoinCompletionEvent event;
    std::int32_t dispatch_status;
};
// true means recovery completed; false preserves the original cache exception.
// Handler must establish attempt identity/ownership before any recovery action.
using JoinCacheFailureHandler=bool(*)(const JoinCacheFailure&);
void set_join_cache_failure_handler(JoinCacheFailureHandler) noexcept;
// Candidate only. Install with cache_boundary_hooks_at; no production activation.
std::vector<HookRequest> completion_boundary_hooks_at(std::uintptr_t base);
}
