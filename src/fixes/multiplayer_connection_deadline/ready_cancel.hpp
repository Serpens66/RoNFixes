#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_connection_deadline {
// Only the active synchronous recovery may turn a Ready toggle into cancellation.
// The caller revalidates its exact window/service/lobby before any native access.
class ReadyCancellation final {
public:
    using Validator=bool(*)(void*) noexcept;
    ReadyCancellation(void* window,Validator validator);
    ~ReadyCancellation() noexcept;
    ReadyCancellation(const ReadyCancellation&)=delete;
    ReadyCancellation& operator=(const ReadyCancellation&)=delete;
    static bool applies(void* window) noexcept;
    static bool valid() noexcept;
    static bool blocks_timer(void* window) noexcept;
private:
    void* window_;
    Validator validator_;
    ReadyCancellation* previous_;
    static thread_local ReadyCancellation* current_;
};
// Requires the cancellation hooks and missing-local-slot guard to be installed.
bool recover_interrupted(void* window,ReadyCancellation::Validator validator);
std::vector<HookRequest> ready_cancel_hooks(std::uintptr_t executable);
}
