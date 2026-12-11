#pragma once
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>

namespace rf::multiplayer_start_attempt {
enum class Kind { start, cancel };
enum class Delivery { unknown, stale, duplicate, accepted };
struct Context {
    std::uintptr_t service{};
    std::uintptr_t window{};
    std::wstring lobby;
    bool operator==(const Context&) const = default;
};

// This owns no game objects. Native adapters must run on the owning game thread
// and report Leave/StopSession/modal boundaries before forwarding game callbacks.
class Lifecycle {
    enum class Phase { pending, invalidated, delivered };
    struct Attempt {
        const Context context;
        const Kind kind;
        const std::shared_ptr<const char> owner;
        Phase phase{Phase::pending};
    };
public:
    using Ticket = std::shared_ptr<Attempt>;
    Lifecycle() : thread_(std::this_thread::get_id()), owner_(std::make_shared<const char>(char{})) {}
    Lifecycle(const Lifecycle&) = delete;
    Lifecycle& operator=(const Lifecycle&) = delete;

    Ticket begin(Context context, Kind kind) {
        check_thread();
        if (!context.service || !context.window || context.lobby.empty()) return {};
        auto next = std::make_shared<Attempt>(Attempt{std::move(context), kind, owner_});
        auto [slot, inserted] = current_.try_emplace(next->context.service, next);
        if (!inserted) {
            invalidate(slot->second);
            slot->second = next;
        }
        return next;
    }
    bool bind(std::uintptr_t callback, const Ticket& ticket) {
        check_thread();
        if (!callback || !ticket || ticket->owner != owner_) return false;
        return callbacks_.emplace(callback, ticket).second;
    }
    bool copy(std::uintptr_t source, std::uintptr_t destination) {
        check_thread();
        auto it = callbacks_.find(source);
        if (it == callbacks_.end() || !destination) return false;
        // Retain the identity before insertion can rehash the address map.
        auto ticket = it->second;
        return callbacks_.emplace(destination, std::move(ticket)).second;
    }
    void destroy(std::uintptr_t callback) {
        check_thread();
        callbacks_.erase(callback);
    }
    void leave_or_stop(std::uintptr_t service) {
        check_thread();
        auto it = current_.find(service);
        if (it != current_.end()) {
            invalidate(it->second);
            current_.erase(it);
        }
    }
    void leave_lobby(std::uintptr_t service, const std::wstring& lobby) {
        check_thread();
        auto it = current_.find(service);
        // Service Leave accepts an explicit ID, including an already obsolete ID.
        // Such cleanup must not retire a start belonging to the new lobby.
        if (it != current_.end() && it->second->context.lobby == lobby) {
            invalidate(it->second);
            current_.erase(it);
        }
    }
    void close_window(std::uintptr_t window) {
        check_thread();
        for (auto it = current_.begin(); it != current_.end();) {
            if (it->second->context.window == window) {
                invalidate(it->second);
                it = current_.erase(it);
            } else ++it;
        }
    }
    // Outer lock completion writes m_isUpdating before invoking the inner callback.
    // Validate there without consuming the one delivery owed to the inner callback.
    Delivery status(std::uintptr_t callback) {
        check_thread();
        auto it = callbacks_.find(callback);
        if (it == callbacks_.end()) return Delivery::unknown;
        auto ticket = it->second;
        if (ticket->phase == Phase::delivered) return Delivery::duplicate;
        if (ticket->phase == Phase::invalidated) return Delivery::stale;
        auto active = current_.find(ticket->context.service);
        if (active == current_.end() || active->second != ticket) {
            invalidate(ticket);
            return Delivery::stale;
        }
        return Delivery::accepted;
    }
    Delivery inspect(std::uintptr_t callback, const Context& live) {
        auto result = status(callback);
        if (result != Delivery::accepted) return result;
        auto ticket = callbacks_.at(callback);
        if (ticket->context != live) {
            invalidate(ticket);
            current_.erase(ticket->context.service);
            return Delivery::stale;
        }
        return Delivery::accepted;
    }
    Delivery claim(std::uintptr_t callback, const Context& live) {
        auto result = inspect(callback, live);
        if (result != Delivery::accepted) return result;
        auto ticket = callbacks_.at(callback);
        auto active = current_.find(ticket->context.service);
        // Consume before calling external code: reentrant attempts cannot be
        // removed later by cleanup belonging to this completed attempt.
        ticket->phase = Phase::delivered;
        current_.erase(active);
        return Delivery::accepted;
    }
private:
    static void invalidate(const Ticket& ticket) {
        if (ticket->phase == Phase::pending) ticket->phase = Phase::invalidated;
    }
    void check_thread() const {
        if (std::this_thread::get_id() != thread_)
            throw std::logic_error("Start lifecycle used outside its owning thread");
    }
    const std::thread::id thread_;
    const std::shared_ptr<const char> owner_;
    std::unordered_map<std::uintptr_t, Ticket> current_;
    std::unordered_map<std::uintptr_t, Ticket> callbacks_;
};
}
