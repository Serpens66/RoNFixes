#include "core/health.hpp"
#include "thread_bound.hpp"
#include <windows.h>
namespace rf::multiplayer_creation_attempt {
ThreadBoundObserver::~ThreadBoundObserver(){delete bridge_.load();}
bool ThreadBoundObserver::healthy() const noexcept {
    auto p=bridge_.load();return healthy_.load() && (!p || p->healthy());
}
void ThreadBoundObserver::started(const Identity& attempt) noexcept {
    if(!healthy())return;
    try {
        if(!attempt || !attempt->service || !attempt->generation){rf::latch_runtime_failure(healthy_,"creation_thread",__func__);return;}
        std::lock_guard lock(initialization_);
        if(!healthy())return;
        const auto tid=GetCurrentThreadId();
        if(owner_.load()) {
            if(owner_.load()!=tid){rf::latch_runtime_failure(healthy_,"creation_thread",__func__);return;}
        } else {
            auto p=new CreationBridge(tid,leave_,clear_,client_vtable_,reset_);
            bridge_.store(p);owner_.store(tid);
        }
        bridge_.load()->started(attempt);
    }catch(...){rf::latch_runtime_failure(healthy_,"creation_thread",__func__);}
}
CreationBridge* ThreadBoundObserver::get() noexcept {
    if(!healthy())return nullptr;
    const auto tid=owner_.load();if(!tid)return nullptr;
    if(tid!=GetCurrentThreadId()){rf::latch_runtime_failure(healthy_,"creation_thread",__func__);return nullptr;}
    return bridge_.load();
}
void ThreadBoundObserver::retiring(std::uintptr_t service) noexcept {if(auto p=get())p->retiring(service);}
bool ThreadBoundObserver::accepts(const Identity& a) noexcept {auto p=get();return !p || p->accepts(a);}
Identity ThreadBoundObserver::clearing(std::uintptr_t proxy,std::uintptr_t handle) noexcept {auto p=get();return p?p->clearing(proxy,handle):Identity{};}
void ThreadBoundObserver::cleared(const Identity& a) noexcept {if(auto p=get())p->cleared(a);}
void ThreadBoundObserver::network_bound(const Identity& a,const std::uintptr_t* slot) noexcept {if(auto p=get())p->network_bound(a,slot);}
void ThreadBoundObserver::bound(const Identity& a,const EntityKey* key) noexcept {
    if(!owner_.load()){rf::latch_runtime_failure(healthy_,"creation_thread",__func__);return;}
    if(auto p=get())p->bound(a,key);
}
void ThreadBoundObserver::pf_failed(const Identity& a,std::int32_t r) noexcept {if(auto p=get())p->pf_failed(a,r);}
void ThreadBoundObserver::client_failed(const Identity& a) noexcept {if(auto p=get())p->client_failed(a);}
void ThreadBoundObserver::party_failed(const Identity& a) noexcept {if(auto p=get())p->party_failed(a);}
void ThreadBoundObserver::update_failed(const Identity& a,std::int32_t r) noexcept {if(auto p=get())p->update_failed(a,r);}
void ThreadBoundObserver::event(std::uintptr_t proxy,const std::uintptr_t* change) noexcept {if(auto p=get())p->event(proxy,change);}
}
