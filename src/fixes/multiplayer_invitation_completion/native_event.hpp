#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_invitation_completion {
// Values only: token is an opaque identity and must never be dereferenced here.
struct TerminalEvent {std::uintptr_t proxy,token,handle;std::int32_t result;};
class EventObserver {
public:
 virtual ~EventObserver()=default;
 // Called before native pop and SDK Finish. Do not reenter the game or retain
 // an SDK pointer. Consumer owns thread/lifecycle validation and deduplication.
 virtual void completed(TerminalEvent event) noexcept=0;
};
// Exact binary identity gate and module/observer lifetime pinning required.
// Candidate only; no runtime module/config registration.
std::vector<HookRequest> terminal_event_hooks_at(std::uintptr_t base,EventObserver* observer);
}
