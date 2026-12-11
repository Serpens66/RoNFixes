#include "bundle.hpp"
#include "native.hpp"
#include "fixes/multiplayer_close_guard/module.hpp"
namespace rf::multiplayer_creation_attempt {
std::vector<HookRequest> lifecycle_hooks_at(std::uintptr_t base) {
    multiplayer_close_guard::set_retirement_observer(notify_service_retiring);
    auto requests=rollback_hooks_at(base);
    auto close=multiplayer_close_guard::hooks_at(base);
    requests.insert(requests.end(),close.begin(),close.end());
    return requests;
}
}
