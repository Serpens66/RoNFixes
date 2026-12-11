#pragma once
#include "policy.hpp"
#include <thread>
#include <unordered_map>

namespace rf::multiplayer_update_completion {
// Metadata only: no native ownership, reads, or callback invocation. All copies
// share one request identity, while native addresses are merely lookup keys.
class CallbackBindings {
    struct Request {
        const std::uintptr_t proxy;
        const std::shared_ptr<Epoch> epoch;
        const std::uint64_t expected;
        bool completion_seen{};
    };
public:
    using Ticket = std::shared_ptr<Request>;
    enum class Status { unknown, stale, duplicate, accepted };
    struct Claim { Status status; Ticket ticket; };
    CallbackBindings() : thread_(std::this_thread::get_id()) {}
    CallbackBindings(const CallbackBindings&) = delete;
    CallbackBindings& operator=(const CallbackBindings&) = delete;
    bool capture(std::uintptr_t callback, std::uintptr_t proxy,
                 std::shared_ptr<Epoch> epoch, std::uint64_t expected) {
        check_thread();
        if (!callback || !proxy || !epoch || !epoch->active()) return false;
        return bindings_.emplace(callback, std::make_shared<Request>(Request{proxy,std::move(epoch),expected})).second;
    }
    bool copy(std::uintptr_t source, std::uintptr_t destination) {
        check_thread();
        auto it = bindings_.find(source);
        if (it == bindings_.end() || !destination) return false;
        auto ticket = it->second;
        return bindings_.emplace(destination,std::move(ticket)).second;
    }
    void destroyed(std::uintptr_t callback) {
        check_thread();
        bindings_.erase(callback);
    }
    Claim inspect(std::uintptr_t callback) const {
        check_thread();
        auto it = bindings_.find(callback);
        if (it == bindings_.end()) return {Status::unknown,{}};
        auto ticket = it->second;
        // No dereference of captured proxy is needed to reject a retired request.
        if (!ticket->epoch->active()) return {Status::stale,ticket};
        if (ticket->completion_seen) return {Status::duplicate,ticket};
        return {Status::accepted,ticket};
    }
    Claim claim(std::uintptr_t callback) {
        auto result=inspect(callback);
        if (result.status==Status::accepted) result.ticket->completion_seen=true;
        return result;
    }
private:
    void check_thread() const {
        if (std::this_thread::get_id()!=thread_)
            throw std::logic_error("update callback registry used on foreign thread");
    }
    const std::thread::id thread_;
    std::unordered_map<std::uintptr_t,Ticket> bindings_;
};
}
