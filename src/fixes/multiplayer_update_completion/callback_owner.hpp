#pragma once
#include <stdexcept>
#include <utility>

namespace rf::multiplayer_update_completion {
// Exact x86 callback contracts audited at proxy 0x385e0 / 0x38570.
// The adapter supplies validated, pinned native entry points. No foreign STL
// method is synthesized, and no pointer into an SDK state change is retained.
class CallbackOwner {
public:
    using Copy = void* (__thiscall*)(void*, void*);
    using Destroy = void (__thiscall*)(void*, unsigned);
    CallbackOwner() = default;
    CallbackOwner(void* source, Copy copy, Destroy destroy) : destroy_(destroy) {
        if (!source || !copy || !destroy)
            throw std::invalid_argument("missing callback ownership contract");
        // Native Copy owns partial construction until it returns successfully.
        object_ = copy(source, nullptr);
        if (!object_) throw std::runtime_error("native callback copy returned null");
    }
    ~CallbackOwner() { reset(); }
    CallbackOwner(const CallbackOwner&) = delete;
    CallbackOwner& operator=(const CallbackOwner&) = delete;
    CallbackOwner(CallbackOwner&& other) noexcept
        : object_(std::exchange(other.object_, nullptr)), destroy_(other.destroy_) {}
    CallbackOwner& operator=(CallbackOwner&& other) noexcept {
        if (this != &other) {
            reset();
            object_ = std::exchange(other.object_, nullptr);
            destroy_ = other.destroy_;
        }
        return *this;
    }
    void* get() const noexcept { return object_; }
    void reset() noexcept {
        // Clear ownership before invoking native destruction, which may re-enter.
        auto object = std::exchange(object_, nullptr);
        if (object) destroy_(object, 1);
    }
private:
    void* object_{};
    Destroy destroy_{};
};
}
