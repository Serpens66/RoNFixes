#pragma once
#include "hooks/manager.hpp"
#include <string_view>
#include <optional>
#include "lifecycle.hpp"
namespace rf::multiplayer_start_attempt {
// Development adapter only. Caller must verify both full build identities and
// install both sets before game callbacks begin. No hot attach or removal.
// Identical preparation may retry after full rollback, before the first callback.
// Register before callbacks begin. Observers run inside the saved native
// environment, before the original teardown. They must not call game code.
struct SessionObservers {
    void (*service)(std::uintptr_t) noexcept{};
    void (*lobby)(std::uintptr_t,std::wstring_view) noexcept{};
    void (*window)(std::uintptr_t) noexcept{};
};
void set_session_observers(SessionObservers observers);
void prepare(std::uintptr_t executable, std::uintptr_t proxy);
std::vector<HookRequest> game_hooks();
std::vector<HookRequest> proxy_hooks();
bool healthy() noexcept;
// Read the already-constructed service; never invoke its lazy singleton getter.
// Empty means missing/mismatched session or unavailable tracking. Read failures
// also latch unhealthy; callers must not treat either outcome as a live lobby.
std::optional<Context> connection_context(std::uintptr_t window) noexcept;
}
