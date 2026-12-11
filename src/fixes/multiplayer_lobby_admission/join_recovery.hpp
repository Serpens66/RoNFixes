#pragma once
#include "completion_boundary.hpp"
#include "leave_native.hpp"
#include "../multiplayer_creation_attempt/controller.hpp"
namespace rf::multiplayer_lobby_admission {
// Owns attempt metadata on the native owner thread. The production binding
// retains the coordinator through SDK shutdown; the service remains native-owned.
class JoinRecovery final : public multiplayer_creation_attempt::JoinBindingObserver {
public:
    using Identity=multiplayer_creation_attempt::Identity;
    using Key=multiplayer_creation_attempt::EntityKey;
    using Controller=multiplayer_creation_attempt::RollbackController;
    JoinRecovery(unsigned long owner,multiplayer_creation_attempt::LeaveLobby leave,
                 multiplayer_creation_attempt::ClearLobby clear):owner_(owner),rollback_(owner,leave,clear) {}
    void started(const Identity&) noexcept override;
    void accepted(const Identity&,const Key&,std::uintptr_t) noexcept override;
    void retiring(std::uintptr_t) noexcept override;
    void event(std::uintptr_t,const std::uintptr_t*) noexcept override;
    Identity clearing(std::uintptr_t,std::uintptr_t) noexcept override;
    void cleared(const Identity&) noexcept override;
    bool recover(const JoinCacheFailure&);
    bool healthy() const noexcept {return healthy_.load() && bindings_.healthy();}
    Controller::Result last_request() const noexcept {return last_request_;}
    Controller::Event last_event() const noexcept {return last_event_;}
private:
    bool on_thread() noexcept;
    struct Root {Identity attempt;bool bound{};};
    unsigned long owner_;
    std::atomic<bool> healthy_{true};
    JoinBindings bindings_;
    Controller rollback_;
    std::unordered_map<std::uintptr_t,Root> roots_;
    Controller::Result last_request_{Controller::Outcome::blocked};
    Controller::Event last_event_{Controller::Event::ignored};
};
}
