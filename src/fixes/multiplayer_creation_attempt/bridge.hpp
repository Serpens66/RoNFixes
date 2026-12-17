#pragma once
#include "controller.hpp"
#include "client_pin.hpp"
namespace rf::multiplayer_creation_attempt {
using ResetNetwork = void(__thiscall*)(void*);
// Creation rollback. Runtime retains this state until process exit; tests own it explicitly.
class CreationBridge final : public CreationObserver {
public:
    enum class NetworkOutcome { disabled, not_current, detached, mismatch, reset_returned, reset_failed };
    CreationBridge(unsigned long owner_thread,LeaveLobby leave,ClearLobby clear,std::uintptr_t client_vtable = 0,ResetNetwork reset = nullptr)
        : thread_(owner_thread),client_vtable_(client_vtable),reset_(reset),controller_(owner_thread,leave,clear) {}
    void started(const Identity& attempt) noexcept override;
    void retiring(std::uintptr_t service) noexcept override;
    bool accepts(const Identity& attempt) noexcept override;
    Identity clearing(std::uintptr_t proxy,std::uintptr_t handle) noexcept override;
    void cleared(const Identity& attempt) noexcept override;
    void network_bound(const Identity& attempt,const std::uintptr_t* slot) noexcept override;
    // Slot identity only; caller must separately establish current attempt ownership.
    bool network_matches(const Identity& attempt) noexcept;
    void bound(const Identity& attempt,const EntityKey* key) noexcept override;
    void pf_failed(const Identity& attempt,std::int32_t result) noexcept override;
    void client_failed(const Identity& attempt) noexcept override;
    void party_failed(const Identity& attempt) noexcept override;
    void update_failed(const Identity& attempt,std::int32_t result) noexcept override;
    void event(std::uintptr_t proxy,const std::uintptr_t* change) noexcept override;
    bool healthy() const noexcept {return healthy_.load();}
    // These diagnostics are read only on the owner thread.
    NetworkOutcome last_network() const noexcept {return last_network_;}
    RollbackController::Result last_request() const noexcept {return last_request_;}
    RollbackController::Event last_event() const noexcept {return last_event_;}
private:
    struct Binding {Identity attempt;std::string id,type;bool requested{};std::unique_ptr<ClientPin> client;};
    void creation_failed(const Identity& attempt) noexcept;
    NetworkOutcome reset_network(Binding& binding) noexcept;
    bool on_thread() noexcept;
    bool retired(const Identity& attempt) const noexcept;
    void release_through(std::uintptr_t service,std::uint64_t generation);
    struct Roots {std::uint64_t latest{},retired_through{};};
    std::unordered_map<std::uintptr_t,Roots> roots_;
    unsigned long thread_;
    std::uintptr_t client_vtable_;
    ResetNetwork reset_;
    NetworkOutcome last_network_{NetworkOutcome::disabled};
    std::atomic<bool> healthy_{true};
    RollbackController controller_;
    std::unordered_map<Attempt*,Binding> bindings_;
    RollbackController::Result last_request_{RollbackController::Outcome::blocked};
    RollbackController::Event last_event_{RollbackController::Event::ignored};
};
}
