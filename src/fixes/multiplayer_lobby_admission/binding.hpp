#pragma once
#include "thread_bound.hpp"
#include <memory>
namespace rf::multiplayer_lobby_admission {
// Bootstrap only. Declare before HookManagers so rollback removes hooks first.
class Binding {
public:
    Binding()=default;
    Binding(const Binding&)=delete;
    Binding& operator=(const Binding&)=delete;
    ~Binding();
    void prepare(std::uintptr_t base,multiplayer_creation_attempt::LeaveLobby,
                 multiplayer_creation_attempt::ClearLobby);
    const std::vector<HookRequest>& hooks() const noexcept {return requests_;}
    void retain() noexcept {(void)observer_.release();}
private:
    std::unique_ptr<ThreadBoundRecovery> observer_;
    std::vector<HookRequest> requests_;
};
}
