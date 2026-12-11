#pragma once
#include "bridge.hpp"
#include <mutex>
namespace rf::multiplayer_creation_attempt {
// Construct at bootstrap, bind at native root capture. Destroy only after callbacks stop.
class ThreadBoundObserver final : public CreationObserver {
public:
    ThreadBoundObserver(LeaveLobby leave,ClearLobby clear,std::uintptr_t client_vtable=0,ResetNetwork reset=nullptr)
        : leave_(leave),clear_(clear),client_vtable_(client_vtable),reset_(reset) {}
    ~ThreadBoundObserver();
    void started(const Identity&) noexcept override;
    void retiring(std::uintptr_t) noexcept override;
    bool accepts(const Identity&) noexcept override;
    Identity clearing(std::uintptr_t,std::uintptr_t) noexcept override;
    void cleared(const Identity&) noexcept override;
    void network_bound(const Identity&,const std::uintptr_t*) noexcept override;
    void bound(const Identity&,const EntityKey*) noexcept override;
    void pf_failed(const Identity&,std::int32_t) noexcept override;
    void client_failed(const Identity&) noexcept override;
    void party_failed(const Identity&) noexcept override;
    void update_failed(const Identity&,std::int32_t) noexcept override;
    void event(std::uintptr_t,const std::uintptr_t*) noexcept override;
    bool healthy() const noexcept;
    unsigned long owner_thread() const noexcept{return owner_.load();}
private:
    CreationBridge* get() noexcept;
    LeaveLobby leave_;
    ClearLobby clear_;
    std::uintptr_t client_vtable_;
    ResetNetwork reset_;
    std::mutex initialization_;
    std::atomic<unsigned long> owner_{};
    std::atomic<CreationBridge*> bridge_{};
    std::atomic<bool> healthy_{true};
};
}
