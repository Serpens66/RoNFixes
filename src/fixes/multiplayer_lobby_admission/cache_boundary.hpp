#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_lobby_admission {
// Candidate only: identify the cache call's failure, never replay a callback here.
class CacheBoundary {
public:
    enum class State {none,entered,returned,failed,ambiguous};
    using Refresh=void(__thiscall*)(void*,std::uintptr_t,unsigned);
    CacheBoundary(std::uintptr_t manager,std::uintptr_t handle,unsigned chat)
      :previous_(top_),manager_(manager),handle_(handle),chat_(chat){top_=this;}
    ~CacheBoundary(){top_=previous_;}
    CacheBoundary(const CacheBoundary&)=delete;
    CacheBoundary& operator=(const CacheBoundary&)=delete;
    State state() const noexcept {return state_;}
    static void dispatch(Refresh,void*,std::uintptr_t,unsigned);
private:
    static thread_local CacheBoundary* top_;
    CacheBoundary* previous_;
    std::uintptr_t manager_,handle_;unsigned chat_;
    State state_=State::none;
};
std::vector<HookRequest> cache_boundary_hooks_at(std::uintptr_t base);
}
