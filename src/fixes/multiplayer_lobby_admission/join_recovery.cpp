#include "join_recovery.hpp"
#include "core/health.hpp"
#include <windows.h>
#include <exception>
#include <type_traits>
namespace rf::multiplayer_lobby_admission {
namespace ca=multiplayer_creation_attempt;
bool JoinRecovery::on_thread() noexcept {
    if(!owner_ || GetCurrentThreadId()!=owner_)healthy_=false;
    return healthy();
}
void JoinRecovery::started(const Identity& attempt) noexcept {
    if(!on_thread() || !attempt || !attempt->service || !attempt->generation)return;
    try {
        auto& root=roots_[attempt->service];
        if(root.attempt && root.attempt->generation>=attempt->generation)return;
        // A new root revokes old cleanup even before it obtains an SDK handle.
        rollback_.retire_service(attempt->service);
        root={attempt,false};bindings_.started(attempt);
    }catch(...){healthy_=false;}
}
void JoinRecovery::accepted(const Identity& attempt,const Key& key,std::uintptr_t context) noexcept {
    if(!on_thread() || !attempt)return;
    try {
        bindings_.accepted(attempt,key,context);
        auto it=roots_.find(attempt->service);
        if(it==roots_.end() || it->second.attempt!=attempt || it->second.bound || !bindings_.snapshot(attempt))return;
        if(!rollback_.bind(attempt)){healthy_=false;return;}
        it->second.bound=true;
    }catch(...){healthy_=false;}
}
void JoinRecovery::retiring(std::uintptr_t service) noexcept {
    bindings_.retire_service(service);LeaveScope::retire_service(service);
    // Cross-thread retirement revokes subsequent work instead of touching the
    // owner-thread controller. This is fail-closed, not synchronization of native destruction.
    if(!on_thread())return;
    try {rollback_.retire_service(service);}catch(...){healthy_=false;}
}
void JoinRecovery::event(std::uintptr_t proxy,const std::uintptr_t* change) noexcept {
    if(!on_thread() || !change || change[0]!=6)return;
    try {last_event_=rollback_.completed(change[3],change[1],proxy);}catch(...){healthy_=false;}
}
JoinRecovery::Identity JoinRecovery::clearing(std::uintptr_t proxy,std::uintptr_t handle) noexcept {
    if(!on_thread() || proxy<0x2c8 || !handle)return {};
    try {
        auto it=roots_.find(proxy-0x2c8);
        if(it==roots_.end() || !bindings_.snapshot(it->second.attempt) || it->second.attempt->handle()!=handle)return {};
        return *reinterpret_cast<const std::uintptr_t*>(proxy+0x46c)==handle?it->second.attempt:Identity{};
    }catch(...){healthy_=false;return {};}
}
void JoinRecovery::cleared(const Identity& attempt) noexcept {
    if(!on_thread() || !attempt)return;
    try {
        if(bindings_.snapshot(attempt) && !*reinterpret_cast<const std::uintptr_t*>(attempt->service+0x2c8+0x46c))
            rollback_.cache_cleared(attempt);
    }catch(...){healthy_=false;}
}
bool JoinRecovery::recover(const JoinCacheFailure& failure) {
    if(!on_thread() || !ca::healthy())return false;
    Identity attempt;
    std::optional<LeaveScope> leave;
    std::optional<ca::Invocation> invocation;
    std::optional<JoinBindings::Snapshot> claimed;
    static_assert(std::is_nothrow_move_assignable_v<decltype(claimed)>);
    try {
        attempt=ca::registry().find(reinterpret_cast<std::uintptr_t>(failure.nested_callback));
        auto match=bindings_.successful_completion(attempt,failure.proxy,failure.dispatch_status,failure.event);
        if(!match)return false;
        leave.emplace(attempt,Key{match->id.c_str(),match->type.c_str()});
        invocation.emplace(ca::registry(),reinterpret_cast<std::uintptr_t>(failure.nested_callback));
        claimed=bindings_.claim_cache_failure(attempt,failure.proxy,failure.dispatch_status,failure.event);
        if(!claimed)return false;
    }catch(...){
        // Decline before the notification claim so the caller rethrows its
        // original cache exception. Once claimed, receiver exceptions propagate below.
        rf::latch_runtime_failure(healthy_,"admission","prepare_join_recovery");
        return false;
    }
    std::exception_ptr error;
    try {
        std::int32_t result=static_cast<std::int32_t>(0x80004005u);
        auto table=*reinterpret_cast<void***>(failure.nested_callback);
        reinterpret_cast<void(__thiscall*)(void*,std::int32_t*)>(table[2])(failure.nested_callback,&result);
    }catch(...){error=std::current_exception();}
    try {
        // Upper error handling can retire this session, start a newer root, or
        // submit Leave itself. Recheck after it returns, including on exception.
        if(on_thread() && bindings_.snapshot(attempt) && leave->claim_fallback(attempt))
            last_request_=rollback_.request(attempt,claimed->id,claimed->type);
    }catch(...) {
        healthy_=false;
        if(!error)throw;
    }
    if(error)std::rethrow_exception(error);
    return true;
}
}
