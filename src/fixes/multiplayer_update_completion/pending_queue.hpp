#pragma once
#include "callback_owner.hpp"
#include "policy.hpp"
#include <map>
#include <limits>
#include <thread>
#include <vector>

namespace rf::multiplayer_update_completion {
// Own state only. The adapter must obtain a fresh observation before EACH claim,
// since delivering one result can retire the lobby or begin another operation.
class PendingQueue {
public:
    using Token = std::uint64_t;
    struct Observation {
        std::shared_ptr<Epoch> epoch;
        std::optional<std::uint64_t> published;
        std::uint64_t now;
    };
    struct Entry {
        Pending pending;
        CallbackOwner callback;
        Decision decision{Action::wait};
        Entry(std::shared_ptr<Epoch> epoch, std::uint64_t expected,
              std::uint64_t deadline, std::int32_t timeout, CallbackOwner owner)
            : pending(std::move(epoch), expected, deadline, timeout), callback(std::move(owner)) {}
    };
    using Claimed = std::unique_ptr<Entry>;
    PendingQueue() : thread_(std::this_thread::get_id()) {}
    PendingQueue(const PendingQueue&) = delete;
    PendingQueue& operator=(const PendingQueue&) = delete;

    Token add(std::shared_ptr<Epoch> epoch, std::uint64_t expected,
              std::uint64_t deadline, std::int32_t timeout, CallbackOwner owner) {
        check_thread();
        if (!owner.get()) throw std::invalid_argument("missing retained callback");
        if (next_ == std::numeric_limits<Token>::max())
            throw std::overflow_error("update token exhausted");
        auto entry = std::make_unique<Entry>(std::move(epoch), expected, deadline, timeout, std::move(owner));
        auto token = next_++;
        entries_.emplace(token, std::move(entry));
        return token;
    }
    std::vector<Token> snapshot() const {
        check_thread();
        std::vector<Token> result;
        for (const auto& pair : entries_) result.push_back(pair.first);
        return result;
    }
    Claimed completed(Token token, std::int32_t dispatcher,
                      std::optional<std::int32_t> sdk, const Observation& view) {
        check_thread();
        auto it = entries_.find(token);
        if (it == entries_.end()) return {};
        auto d = it->second->pending.completed(dispatcher, sdk, view.epoch, view.published, view.now);
        return claim(it, d);
    }
    bool needs_snapshot(Token token, const std::shared_ptr<Epoch>& current) const {
        check_thread();
        auto it = entries_.find(token);
        return it != entries_.end() && it->second->pending.current_in(current);
    }
    Claimed poll(Token token, const Observation& view) {
        check_thread();
        auto it = entries_.find(token);
        if (it == entries_.end()) return {};
        return claim(it, it->second->pending.poll(view.epoch, view.published, view.now));
    }
private:
    using Entries = std::map<Token, Claimed>;
    Claimed claim(Entries::iterator it, Decision d) {
        if (d.action == Action::wait) return {};
        if (d.action == Action::already_finished)
            throw std::logic_error("finished update remained queued");
        auto result = std::move(it->second);
        entries_.erase(it); // No iterator or registry ownership survives delivery.
        result->decision = d;
        return result; // Caller delivers/discards AND destroys outside this method.
    }
    void check_thread() const {
        if (std::this_thread::get_id() != thread_)
            throw std::logic_error("update queue used on foreign thread");
    }
    const std::thread::id thread_;
    Token next_{1};
    Entries entries_;
};
}
