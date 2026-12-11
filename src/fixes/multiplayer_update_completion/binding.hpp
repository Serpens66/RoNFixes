#pragma once
#include "lifetime.hpp"
namespace rf::multiplayer_update_completion {
// Declare before HookManagers, so rollback removes all hooks before this dies.
class Binding {
public:
    ~Binding(){
        if(!observer_)return;
        if(subscribed_)multiplayer_creation_attempt::set_clear_boundary_observer(nullptr);
        const bool native=reset_native_preparation(observer_.get());
        const bool lifetime=reset_lifetime_preparation(observer_.get());
        // A callback may retain native ownership. Never release it during DLL teardown.
        if(!native||!lifetime)(void)observer_.release();
    }
    void prepare(std::uint32_t base){
        if(observer_)throw std::logic_error("update binding already prepared");
        // Service() uses this native static-initializer guard: zero is unstarted,
        // -1 is constructing, other values denote completed initialization.
        if(NativeAccess::field<std::int32_t>(base,0xc3a84)!=0)
            throw std::logic_error("update completion requires unconstructed CrossPlayService");
        observer_=std::make_unique<Observer>(base);
        prepare_native(base,observer_.get());prepare_lifetime(observer_.get());
        multiplayer_creation_attempt::set_clear_boundary_observer(observer_.get());
        subscribed_=true;
    }
    std::vector<HookRequest> hooks()const{
        if(!observer_)throw std::logic_error("update binding not prepared");
        auto result=native_hooks();auto lifetime=lifetime_hooks();
        result.insert(result.end(),lifetime.begin(),lifetime.end());return result;
    }
    void retain()noexcept{(void)observer_.release();}
private:
    std::unique_ptr<Observer> observer_;
    bool subscribed_{};
};
}
