#pragma once
#include "core/module.hpp"
#include "leave_observation.hpp"
#include <string>
#include "../multiplayer_creation_attempt/observer.hpp"
namespace rf::multiplayer_lobby_admission {
class LeaveScope {
public:
    using Identity=multiplayer_creation_attempt::Identity;
    using Key=multiplayer_creation_attempt::EntityKey;
    using Api=std::int32_t(__stdcall*)(std::uintptr_t,const Key*,void*);
    LeaveScope(Identity identity,const Key& member);
    ~LeaveScope();
    LeaveScope(const LeaveScope&)=delete;
    LeaveScope& operator=(const LeaveScope&)=delete;
    LeaveObservation::State state() const noexcept {return observation_.state();}
    bool claim_fallback(const Identity& current) noexcept;
    static void retire_service(std::uintptr_t service) noexcept;
    void retire() noexcept {observation_.retire();}
    static std::int32_t dispatch(Api,std::uintptr_t proxy,std::uintptr_t handle,const Key*,void*);
private:
    static std::int32_t forward(LeaveScope*,const Identity&,Api,std::uintptr_t,std::uintptr_t,const Key*,void*);
    static thread_local LeaveScope* top_;
    struct Registry;
    static Registry& registry();
    LeaveScope* global_next_{};
    LeaveScope* previous_;
    Identity identity_;
    std::string member_id_,member_type_;
    LeaveObservation observation_;
};
bool leave_supported(const BuildIdentity&);
// Candidate only: production registration awaits the complete admission coordinator.
std::vector<HookRequest> leave_hooks_at(std::uintptr_t base);
}
