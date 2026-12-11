#pragma once
#include "lifecycle.hpp"
#include <atomic>
#include <mutex>
#include <optional>
#include <utility>

namespace rf::multiplayer_start_attempt {
// Bootstrap may run on a loader thread. Only the first root callback creates
// Lifecycle and binds its thread. No game callbacks run under this mutex.
class ThreadBound {
public:
    bool healthy() const noexcept { return healthy_.load(); }
    bool start(std::uintptr_t callback, Context context, Kind kind) noexcept {
        return guarded([&] {
            if (!life_) life_ = std::make_unique<Lifecycle>();
            if (!life_->bind(callback, life_->begin(std::move(context), kind)))
                throw std::logic_error("Invalid start callback registration");
            return true;
        }).value_or(false);
    }
    // false = unknown source/occupied destination; nullopt = tracking unavailable.
    // The native caller knows whether its callback type requires a tracked source.
    std::optional<bool> copy(std::uintptr_t source, std::uintptr_t destination) noexcept {
        return guarded([&] { return life_ && life_->copy(source, destination); });
    }
    bool destroy(std::uintptr_t callback) noexcept {
        return event([&](Lifecycle& life) { life.destroy(callback); });
    }
    bool leave_or_stop(std::uintptr_t service) noexcept {
        return event([&](Lifecycle& life) { life.leave_or_stop(service); });
    }
    bool leave_lobby(std::uintptr_t service, const std::wstring& lobby) noexcept {
        return event([&](Lifecycle& life) { life.leave_lobby(service, lobby); });
    }
    bool close_window(std::uintptr_t window) noexcept {
        return event([&](Lifecycle& life) { life.close_window(window); });
    }
    // Unavailable evidence is distinct from a stale ticket. The adapter must
    // report degraded protection, not interpret a read/thread failure as staleness.
    std::optional<Delivery> inspect(std::uintptr_t callback, const Context& live) noexcept {
        return guarded([&] { return life_ ? life_->inspect(callback, live) : Delivery::unknown; });
    }
    std::optional<Delivery> status(std::uintptr_t callback) noexcept {
        return guarded([&] { return life_ ? life_->status(callback) : Delivery::unknown; });
    }
    std::optional<Delivery> claim(std::uintptr_t callback, const Context& live) noexcept {
        return guarded([&] { return life_ ? life_->claim(callback, live) : Delivery::unknown; });
    }
private:
    template<class Function>
    auto guarded(Function&& function) noexcept -> std::optional<decltype(function())> {
        // Keep the lock held while latching a bookkeeping exception. A waiting
        // callback must see unhealthy before it can enter the registry.
        std::unique_lock lock(mutex_,std::defer_lock);
        try {
            lock.lock();
            if (!healthy_.load()) return std::nullopt;
            return function();
        } catch (...) {
            healthy_.store(false);
            return std::nullopt;
        }
    }
    template<class Function>
    bool event(Function&& function) noexcept {
        return guarded([&] {
            if (life_) function(*life_);
            return true;
        }).value_or(false);
    }
    std::atomic<bool> healthy_{true};
    std::mutex mutex_;
    std::unique_ptr<Lifecycle> life_;
};
}
