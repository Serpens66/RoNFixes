#pragma once
#include "join_recovery.hpp"
#include "core/health.hpp"
#include <mutex>
namespace rf::multiplayer_lobby_admission {
// Construct at bootstrap, then bind on the first native Join root.
// Retain until all SDK callbacks stop. This does not pin the native service.
class ThreadBoundRecovery final : public multiplayer_creation_attempt::JoinBindingObserver {
public:
    using Identity=multiplayer_creation_attempt::Identity;
    using Key=multiplayer_creation_attempt::EntityKey;
    ThreadBoundRecovery(multiplayer_creation_attempt::LeaveLobby leave,
                        multiplayer_creation_attempt::ClearLobby clear):leave_(leave),clear_(clear) {}
    ~ThreadBoundRecovery(){delete recovery_.load();}
    bool healthy() const noexcept {
        auto p=recovery_.load();return healthy_.load() && (!p || p->healthy());
    }
    unsigned long owner_thread() const noexcept {return owner_.load();}
    void started(const Identity& a) noexcept override {
        if(!healthy())return;
        try {
            if(!a || !a->service || !a->generation){fail(__func__);return;}
            std::lock_guard lock(initialization_);
            if(!healthy())return;
            const auto tid=GetCurrentThreadId();
            if(owner_.load() && owner_.load()!=tid){fail(__func__);return;}
            if(!owner_.load()) {
                auto p=new JoinRecovery(tid,leave_,clear_);
                recovery_.store(p);owner_.store(tid);
            }
            recovery_.load()->started(a);
        }catch(...){fail(__func__);}
    }
    void accepted(const Identity& a,const Key& k,std::uintptr_t ctx) noexcept override {
        if(!owner_.load()){fail(__func__);return;}
        if(auto p=get())p->accepted(a,k,ctx);
    }
    void retiring(std::uintptr_t service) noexcept override {
        // Serialize publication only. Never hold the initialization lock over
        // native callouts; cross-thread retirement must still revoke bindings.
        try {
            JoinRecovery* p;
            {std::lock_guard lock(initialization_);p=recovery_.load();}
            if(p) {
                p->retiring(service);
                if(owner_.load()!=GetCurrentThreadId())fail(__func__);
            }
        }catch(...){fail(__func__);}
    }
    void event(std::uintptr_t proxy,const std::uintptr_t* change) noexcept override {
        if(auto p=get())p->event(proxy,change);
    }
    Identity clearing(std::uintptr_t proxy,std::uintptr_t handle) noexcept override {
        auto p=get();return p?p->clearing(proxy,handle):Identity{};
    }
    void cleared(const Identity& a) noexcept override {if(auto p=get())p->cleared(a);}
    bool recover(const JoinCacheFailure& failure) {
        auto p=get();return p && p->recover(failure);
    }
private:
    void fail(const char* operation) noexcept {rf::latch_runtime_failure(healthy_,"admission_thread",operation);}
    JoinRecovery* get() noexcept {
        if(!healthy())return nullptr;
        const auto tid=owner_.load();if(!tid)return nullptr;
        if(tid!=GetCurrentThreadId()){fail(__func__);return nullptr;}
        return recovery_.load();
    }
    multiplayer_creation_attempt::LeaveLobby leave_;
    multiplayer_creation_attempt::ClearLobby clear_;
    std::mutex initialization_;
    std::atomic<unsigned long> owner_{};
    std::atomic<JoinRecovery*> recovery_{};
    std::atomic<bool> healthy_{true};
};
}
