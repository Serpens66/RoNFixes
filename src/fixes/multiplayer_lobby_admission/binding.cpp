#include "binding.hpp"
namespace rf::multiplayer_lobby_admission {
namespace {
ThreadBoundRecovery* active{};
bool recover(const JoinCacheFailure& failure){return active && active->recover(failure);}
}
Binding::~Binding(){
    if(!observer_)return;
    set_join_cache_failure_handler(nullptr);
    multiplayer_creation_attempt::set_join_binding_observer(nullptr);
    active=nullptr;
    // Observed callbacks may retain state: bootstrap rollback must not free it.
    if(observer_->owner_thread())(void)observer_.release();
}
void Binding::prepare(std::uintptr_t base,multiplayer_creation_attempt::LeaveLobby leave,
                      multiplayer_creation_attempt::ClearLobby clear){
    if(observer_ || active)throw std::logic_error("admission binding already prepared");
    if(!base || !leave || !clear)throw std::invalid_argument("admission binding missing native entry");
    if(*reinterpret_cast<const std::int32_t*>(base+0xc3a84)!=0)
        throw std::logic_error("admission recovery requires unconstructed CrossPlayService");
    auto candidate=std::make_unique<ThreadBoundRecovery>(leave,clear);
    auto requests=multiplayer_creation_attempt::join_tracking_hooks();
    for(auto more:{cache_boundary_hooks_at(base),completion_boundary_hooks_at(base),leave_hooks_at(base)})
        requests.insert(requests.end(),more.begin(),more.end());
    requests_=std::move(requests);observer_=std::move(candidate);
    active=observer_.get();
    multiplayer_creation_attempt::set_join_binding_observer(active);
    set_join_cache_failure_handler(recover);
}
}
