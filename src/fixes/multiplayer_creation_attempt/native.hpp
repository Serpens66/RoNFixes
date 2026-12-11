#pragma once
#include "observer.hpp"
#include "hooks/manager.hpp"
namespace rf::multiplayer_creation_attempt {
CallbackRegistry& registry();
bool healthy() noexcept;
// Configure only while hooks/callbacks are quiescent; observer outlives SDK events.
void set_observer(CreationObserver* observer) noexcept;
// Additional consumer of the EXISTING ClearLobbyData hook. Configure while
// quiescent; the observer must outlive native calls. Cookie belongs to consumer.
// finished(false) means original threw; do not acknowledge a counter reset.
class ClearBoundaryObserver {
public:
    virtual ~ClearBoundaryObserver() = default;
    virtual std::uint64_t clearing(std::uintptr_t proxy, std::uintptr_t handle) noexcept = 0;
    virtual void finished(std::uint64_t cookie, bool completed) noexcept = 0;
    // Shared StopSession/service-destruction notification, before creation cleanup.
    virtual void service_retiring(std::uintptr_t) noexcept {}
};
void set_clear_boundary_observer(ClearBoundaryObserver* observer) noexcept;
// Optional admission consumer of the same StopSession/destructor notification.
// Configure only while quiescent; never replace the existing close-guard observer.
using AdmissionRetirement = void(*)(std::uintptr_t) noexcept;
void set_admission_retirement_observer(AdmissionRetirement observer) noexcept;
void notify_service_retiring(std::uintptr_t service) noexcept;
// Party failure observation requires the stop hook; install this complete set together.
std::vector<HookRequest> rollback_hooks_at(std::uintptr_t base);
std::vector<HookRequest> event_hooks();
std::vector<HookRequest> creation_hooks();
std::vector<HookRequest> callback_hooks_at(std::uintptr_t base);
// Candidate only. Install alongside callback_hooks_at (shared deletion hook).
// Tracks Join root/copies without notifying the Create-specific observer.
std::vector<HookRequest> join_tracking_hooks();
class JoinBindingObserver {
public:
    virtual ~JoinBindingObserver() = default;
    virtual void retiring(std::uintptr_t) noexcept {}
    // Borrowed SDK event, delivered through the existing event hook before native dispatch.
    virtual void event(std::uintptr_t,const std::uintptr_t*) noexcept {}
    virtual Identity clearing(std::uintptr_t,std::uintptr_t) noexcept {return {};}
    virtual void cleared(const Identity&) noexcept {}
    // All game Create/Join roots advance ownership, even before SDK acceptance.
    virtual void started(const Identity&) noexcept {}
    // Key strings are borrowed only for this call; retain owned copies if needed.
    // Submission accepted is not the asynchronous Join completion.
    virtual void accepted(const Identity&,const EntityKey&,std::uintptr_t context) noexcept = 0;
};
// Configure while quiescent; candidate consumer must outlive native callbacks.
void set_join_binding_observer(JoinBindingObserver*) noexcept;
}
