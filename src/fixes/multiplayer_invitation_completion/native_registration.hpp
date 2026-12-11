#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_invitation_completion {
struct Registration {std::uintptr_t proxy,token,handle;};
class RegistrationObserver {
public:
 virtual ~RegistrationObserver()=default;
 // Registration precedes SDK acceptance. Consumer must reconcile rejection,
 // pre-submit exceptions, epoch retirement and terminal-event deduplication.
 virtual void registered(Registration value) noexcept=0;
 // Before native removal/destruction; identity only, no ownership transfer.
 virtual void rejected(Registration value,std::int32_t result) noexcept=0;
};
// Candidate only. Set own_registration=false when passing observe_registration
// to the codec entry hook. Identity gate and pinned observer/module required.
std::vector<HookRequest> registration_hooks_at(std::uintptr_t base,RegistrationObserver* observer,bool own_registration=true);
// Only after registration_hooks_at preparation, while Context is live.
void observe_registration(std::uintptr_t dispatcher,std::uintptr_t token) noexcept;
}
