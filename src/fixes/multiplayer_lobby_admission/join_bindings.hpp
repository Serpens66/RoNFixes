#pragma once
#include "../multiplayer_creation_attempt/native.hpp"
#include <optional>
#include <cstddef>
#include <string>
namespace rf::multiplayer_lobby_admission {
// SDK Join event layout, validated for the x86 2024 build. Strings are event-owned.
struct JoinCompletionEvent {
    std::uint32_t type;std::int32_t result;
    multiplayer_creation_attempt::EntityKey member;
    std::uintptr_t context,handle;
};
static_assert(sizeof(JoinCompletionEvent)==24);
static_assert(offsetof(JoinCompletionEvent,member)==8 && offsetof(JoinCompletionEvent,context)==16 && offsetof(JoinCompletionEvent,handle)==20);
// Candidate state only: no native service pointer reads or SDK calls under its lock.
class JoinBindings final : public multiplayer_creation_attempt::JoinBindingObserver {
public:
    using Identity=multiplayer_creation_attempt::Identity;
    using EntityKey=multiplayer_creation_attempt::EntityKey;
    struct Snapshot {Identity attempt;std::uintptr_t handle,context;std::string id,type;};
    void started(const Identity& attempt) noexcept override {
        if(!valid(attempt))return;
        try {
            std::lock_guard lock(mutex_);
            auto& entry=entries_[attempt->service];
            // Equal/stale root delivery cannot revive a retired attempt.
            if(entry.latest && entry.latest->generation>=attempt->generation)return;
            entry.latest=attempt;entry.retired=false;entry.failure_claimed=false;entry.value.reset();
        }catch(...){healthy_=false;}
    }
    void accepted(const Identity& attempt,const EntityKey& key,std::uintptr_t context) noexcept override {
        if(!valid(attempt))return;
        try {
            std::lock_guard lock(mutex_);
            auto found=entries_.find(attempt->service);
            if(found==entries_.end() || found->second.retired || found->second.latest!=attempt)return;
            auto& entry=found->second;
            if(!attempt->handle() || !context || !key.id || !key.type || !*key.id || !*key.type){healthy_=false;return;}
            // Construct both owned strings before publishing any accepted record.
            Snapshot value{attempt,attempt->handle(),context,key.id,key.type};
            if(entry.value) {
                if(entry.value->handle!=value.handle || entry.value->context!=value.context || entry.value->id!=value.id || entry.value->type!=value.type)healthy_=false;
                return;
            }
            entry.value=std::move(value);
        }catch(...){healthy_=false;}
    }
    void retiring(std::uintptr_t service) noexcept override {retire_service(service);}
    void retire_service(std::uintptr_t service) noexcept {
        try {
            std::lock_guard lock(mutex_);auto found=entries_.find(service);
            if(found!=entries_.end()){found->second.retired=true;found->second.value.reset();}
        }catch(...){healthy_=false;}
    }
    // May allocate when copying strings. A snapshot is evidence, not permission
    // to act later: the coordinator must recheck current ownership before SDK use.
    std::optional<Snapshot> snapshot(const Identity& attempt) {
        std::lock_guard lock(mutex_);
        if(!healthy_.load() || !attempt)return {};
        auto found=entries_.find(attempt->service);
        if(found==entries_.end() || found->second.retired || found->second.latest!=attempt)return {};
        return found->second.value;
    }
    // For the successful-event cache-admission path only. The callback identity
    // must come from the dispatched native callable, never from handle lookup.
    std::optional<Snapshot> successful_completion(const Identity& attempt,std::uintptr_t proxy,
                                                 std::int32_t dispatch_status,const JoinCompletionEvent& event) {
        std::lock_guard lock(mutex_);
        auto* entry=matching_locked(attempt,proxy,dispatch_status,event);
        return entry?entry->value:std::optional<Snapshot>{};
    }
    // Only call after the exact cache boundary reports failure. Claim before
    // calling out: a throwing/reentrant handler must never authorize a replay.
    // This owns notification, not the native service lifetime or SDK cleanup.
    std::optional<Snapshot> claim_cache_failure(const Identity& attempt,std::uintptr_t proxy,
                                               std::int32_t dispatch_status,const JoinCompletionEvent& event) {
        std::lock_guard lock(mutex_);
        auto* entry=matching_locked(attempt,proxy,dispatch_status,event);
        if(!entry || entry->failure_claimed)return {};
        auto owned=entry->value; // Allocation failure leaves the claim available.
        entry->failure_claimed=true;
        return owned;
    }
    bool healthy() const noexcept {return healthy_.load();}
private:
    static bool valid(const Identity& a) noexcept {return a && a->service && a->generation;}
    struct Entry {Identity latest;bool retired{},failure_claimed{};std::optional<Snapshot> value;};
    Entry* matching_locked(const Identity& attempt,std::uintptr_t proxy,std::int32_t dispatch_status,
                           const JoinCompletionEvent& event) {
        if(!healthy_.load() || !attempt || dispatch_status<0 || event.type!=1 || event.result<0
           || proxy!=attempt->service+0x2c8 || !event.member.id || !event.member.type)return nullptr;
        auto found=entries_.find(attempt->service);
        if(found==entries_.end() || found->second.retired || found->second.latest!=attempt || !found->second.value)return nullptr;
        const auto& value=*found->second.value;
        if(event.handle!=value.handle || event.context!=value.context || value.id!=event.member.id || value.type!=event.member.type)return nullptr;
        return &found->second;
    }
    std::mutex mutex_;
    std::unordered_map<std::uintptr_t,Entry> entries_;
    std::atomic<bool> healthy_{true};
};
}
