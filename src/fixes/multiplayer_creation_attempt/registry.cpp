#include "registry.hpp"
#include <limits>
#include <stdexcept>
namespace rf::multiplayer_creation_attempt {
bool Attempt::bind_handle(std::uintptr_t value) noexcept {
    if (!value) return false;
    std::uintptr_t empty = 0;
    return handle_.compare_exchange_strong(empty, value) || empty == value;
}
thread_local Invocation* Invocation::top_ = nullptr;
Invocation::Invocation(CallbackRegistry& registry, std::uintptr_t callback)
    : previous_(top_), registry_(&registry), identity_(registry.find(callback)) {
    // Unknown callbacks deliberately mask an outer known invocation.
    top_ = this;
}
Invocation::~Invocation() { top_ = previous_; }
Identity Invocation::current(const CallbackRegistry& registry) noexcept {
    return top_ && top_->registry_ == &registry ? top_->identity_ : Identity{};
}
Identity CallbackRegistry::begin(std::uintptr_t callback, std::uintptr_t service) {
    if (!callback || !service) return {};
    std::lock_guard lock(mutex_);
    if (callbacks_.contains(callback)) return {};
    if (next_ == std::numeric_limits<std::uint64_t>::max())
        throw std::overflow_error("Creation attempt generation exhausted");
    auto attempt = std::make_shared<Attempt>(next_ + 1, service);
    callbacks_.emplace(callback, attempt);
    ++next_;
    return attempt;
}
Identity CallbackRegistry::find(std::uintptr_t callback) const {
    std::lock_guard lock(mutex_);
    auto found = callbacks_.find(callback);
    return found == callbacks_.end() ? Identity{} : found->second;
}
bool CallbackRegistry::copy(std::uintptr_t source, std::uintptr_t destination) {
    if (!destination) return false;
    std::lock_guard lock(mutex_);
    auto found = callbacks_.find(source);
    if (found == callbacks_.end() || callbacks_.contains(destination)) return false;
    // Copy the shared identity before an insertion can rehash the map.
    auto identity = found->second;
    return callbacks_.emplace(destination, std::move(identity)).second;
}
bool CallbackRegistry::insert(std::uintptr_t callback, const Identity& identity) {
    if (!callback || !identity) return false;
    std::lock_guard lock(mutex_);
    return callbacks_.emplace(callback, identity).second;
}
bool CallbackRegistry::inherit(std::uintptr_t destination, std::uintptr_t service) {
    auto identity = Invocation::current(*this);
    return identity && identity->service == service && insert(destination, identity);
}
void CallbackRegistry::erase(std::uintptr_t callback) {
    Identity retired;
    {
        std::lock_guard lock(mutex_);
        auto found = callbacks_.find(callback);
        if (found == callbacks_.end()) return;
        retired = std::move(found->second);
        callbacks_.erase(found);
    }
}
}
