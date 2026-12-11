#pragma once
#include "hooks/manager.hpp"
#include "callback_owner.hpp"

namespace rf::multiplayer_update_completion {
// The consumer owns thread/health checks and all request state. No SDK event
// pointer may survive completion(). Native receiver exceptions remain visible.
class NativeObserver {
public:
    virtual ~NativeObserver() = default;
    virtual void captured(void* callback) noexcept = 0;
    virtual void copied(void* source, void* destination) noexcept = 0;
    virtual void destroying(void* callback) noexcept = 0;
    virtual bool completion(void* callback, void** event, std::int32_t* result) = 0;
    virtual void after_update(void* proxy) = 0;
};
// Identity-gated, pinned module and process-lifetime observer; quiescent setup only.
void prepare_native(std::uintptr_t proxy_base, NativeObserver* observer);
// After hook removal, before the first callback only. False requires retaining observer.
bool reset_native_preparation(NativeObserver* observer) noexcept;
std::vector<HookRequest> native_hooks();
// Bypass our copy/delete observers for a private retained copy. Its lifetime is
// owned by CallbackOwner, not by the native address-to-request registry.
CallbackOwner retain_native(void* callback);
}
