#include "core/health.hpp"
#include "bridge.hpp"
#include <windows.h>
namespace rf::multiplayer_creation_attempt {
bool CreationBridge::on_thread() noexcept {
    if(!thread_ || GetCurrentThreadId()!=thread_)rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);
    return healthy_.load();
}
void CreationBridge::started(const Identity& attempt) noexcept {
    if(!on_thread() || !attempt)return;
    try {auto& root=roots_[attempt->service];if(attempt->generation>root.latest)root.latest=attempt->generation;}
    catch(...){rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);}
}
bool CreationBridge::retired(const Identity& attempt) const noexcept {
    if(!attempt)return false;
    auto it=roots_.find(attempt->service);
    return it!=roots_.end() && attempt->generation<=it->second.retired_through;
}
void CreationBridge::retiring(std::uintptr_t service) noexcept {
    if(!on_thread() || !service)return;
    try {
        auto& root=roots_[service];
        for(auto& [key,binding]:bindings_) {
            (void)key;
            if(binding.attempt->service!=service)continue;
            binding.retired=true;
            if(binding.attempt->generation>root.latest)root.latest=binding.attempt->generation;
        }
        root.retired_through=root.latest;
        controller_.retire_service(service);
    }catch(...){rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);}
}
bool CreationBridge::accepts(const Identity& attempt) noexcept {
    if(!on_thread() || !attempt)return true;
    if(retired(attempt))return false;
    auto it=bindings_.find(attempt.get());
    if(it==bindings_.end())return true; // Immediate SDK failure has no owned lobby yet.
    if(it->second.requested || it->second.retired)return false;
    for(const auto& [key,other]:bindings_) {
        (void)key;
        if(other.attempt->service==attempt->service && other.attempt->generation>attempt->generation)return false;
    }
    return attempt->handle() && *reinterpret_cast<const std::uintptr_t*>(attempt->service+0x2c8+0x46c)==attempt->handle();
}
Identity CreationBridge::clearing(std::uintptr_t proxy,std::uintptr_t handle) noexcept {
    if(!on_thread() || !proxy || !handle)return {};
    Identity current;
    for(const auto& [address,binding]:bindings_) {
        (void)address;
        const auto& attempt=binding.attempt;
        if(retired(attempt))continue;
        if(attempt->service+0x2c8==proxy && (!current || attempt->generation>current->generation))current=attempt;
    }
    return current && current->handle()==handle && *reinterpret_cast<const std::uintptr_t*>(proxy+0x46c)==handle?current:Identity{};
}
void CreationBridge::cleared(const Identity& attempt) noexcept {
    if(!on_thread() || !attempt || retired(attempt))return;
    try {
        if(!*reinterpret_cast<const std::uintptr_t*>(attempt->service+0x2c8+0x46c)) {
            auto it=bindings_.find(attempt.get());
            if(it!=bindings_.end())it->second.retired=true;
            controller_.cache_cleared(attempt);
        }
    }catch(...){rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);}
}
void CreationBridge::network_bound(const Identity& attempt,const std::uintptr_t* slot) noexcept {
    if(!on_thread() || !client_vtable_ || retired(attempt))return;
    try {
        if(!attempt || reinterpret_cast<std::uintptr_t>(slot)!=attempt->service+0x208) {rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);return;}
        if(!slot[0] && !slot[1])return;
        auto it=bindings_.find(attempt.get());
        if(it==bindings_.end()) {rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);return;}
        if(!it->second.client)it->second.client=std::make_unique<ClientPin>(thread_,client_vtable_);
        if(!it->second.client->bind(slot))rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);
    }catch(...){rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);}
}
bool CreationBridge::network_matches(const Identity& attempt) noexcept {
    if(!on_thread() || !attempt || retired(attempt))return false;
    auto it=bindings_.find(attempt.get());
    return it!=bindings_.end() && it->second.client && it->second.client->matches(reinterpret_cast<const std::uintptr_t*>(attempt->service+0x208));
}
void CreationBridge::bound(const Identity& attempt,const EntityKey* key) noexcept {
    if(!on_thread() || retired(attempt))return;
    try {
        if(!attempt || !key || !key->id || !key->type || !*key->id || !*key->type) {rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);return;}
        if(bindings_.contains(attempt.get()))return;
        Binding binding{attempt,key->id,key->type,false,{},false};
        auto [it,inserted]=bindings_.emplace(attempt.get(),std::move(binding));
        if(!inserted || !controller_.bind(attempt)) {bindings_.erase(attempt.get());rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);}
    }catch(...){rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);}
}
CreationBridge::NetworkOutcome CreationBridge::reset_network(Binding& binding) noexcept {
    if(!reset_)return NetworkOutcome::disabled;
    const auto& attempt=binding.attempt;
    for(const auto& [key,other]:bindings_) {
        (void)key;
        if(other.attempt->service==attempt->service && other.attempt->generation>attempt->generation)
            return NetworkOutcome::not_current;
    }
    auto slot=reinterpret_cast<std::uintptr_t*>(attempt->service+0x208);
    if(!slot[0] && !slot[1])return NetworkOutcome::detached;
    if(!binding.client || !binding.client->matches(slot))return NetworkOutcome::mismatch;
    try {reset_(slot);return NetworkOutcome::reset_returned;}
    catch(...){return NetworkOutcome::reset_failed;}
}
void CreationBridge::update_failed(const Identity& attempt,std::int32_t result) noexcept {
    if(result<0)creation_failed(attempt);
}
void CreationBridge::pf_failed(const Identity& attempt,std::int32_t result) noexcept {if(result<0)creation_failed(attempt);}
void CreationBridge::client_failed(const Identity& attempt) noexcept {creation_failed(attempt);}
void CreationBridge::party_failed(const Identity& attempt) noexcept {creation_failed(attempt);}
void CreationBridge::creation_failed(const Identity& attempt) noexcept {
    if(!on_thread() || !attempt || retired(attempt))return;
    try {
        auto it=bindings_.find(attempt.get());
        if(it==bindings_.end() || it->second.requested || it->second.retired)return;
        // Latch before calling SDK: duplicate or reentrant failure is not a retry.
        auto& binding=it->second; // References survive rehash during a native callback.
        binding.requested=true;
        last_network_=reset_network(binding);
        // Native Reset may reenter StopSession or destroy the service.
        if(!healthy_.load() || retired(attempt))return;
        last_request_=controller_.request(attempt,binding.id,binding.type);
    }catch(...){rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);}
}
void CreationBridge::event(std::uintptr_t proxy,const std::uintptr_t* change) noexcept {
    if(!on_thread() || !proxy || !change || change[0]!=6)return;
    try {last_event_=controller_.completed(change[3],change[1],proxy);}
    catch(...){rf::latch_runtime_failure(healthy_,"creation_bridge",__func__);}
}
}
