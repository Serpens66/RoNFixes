#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
namespace rf::multiplayer_creation_attempt {
class Attempt {
public:
    const std::uint64_t generation;
    const std::uintptr_t service;
    Attempt(std::uint64_t id, std::uintptr_t owner) : generation(id), service(owner) {}
    bool bind_handle(std::uintptr_t handle) noexcept;
    std::uintptr_t handle() const noexcept { return handle_.load(); }
private:
    std::atomic<std::uintptr_t> handle_{};
};
using Identity = std::shared_ptr<Attempt>;
class CallbackRegistry;
// A scope retains its attempt even after callback destruction/address reuse.
class Invocation {
public:
    Invocation(CallbackRegistry& registry, std::uintptr_t callback);
    ~Invocation();
    Invocation(const Invocation&) = delete;
    Invocation& operator=(const Invocation&) = delete;
    static Identity current(const CallbackRegistry& registry) noexcept;
private:
    static thread_local Invocation* top_;
    Invocation* previous_;
    CallbackRegistry* registry_;
    Identity identity_;
};
// No native memory access or SDK actions. Native hooks own the process-lifetime registry.
class CallbackRegistry {
public:
    Identity begin(std::uintptr_t callback, std::uintptr_t service);
    Identity find(std::uintptr_t callback) const;
    bool copy(std::uintptr_t source, std::uintptr_t destination);
    bool inherit(std::uintptr_t destination, std::uintptr_t service);
    void erase(std::uintptr_t callback);
private:
    bool insert(std::uintptr_t callback, const Identity& identity);
    mutable std::mutex mutex_;
    std::uint64_t next_{};
    std::unordered_map<std::uintptr_t, Identity> callbacks_;
};
}
