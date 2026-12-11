#pragma once
#include "registry.hpp"
#include <optional>
namespace rf::multiplayer_creation_attempt {
class RollbackLedger {
public:
    enum class Submission { submitting, accepted, rejected };
    struct State {
        Submission submission;
        bool completed;
        bool cleaned;
        std::int32_t result;
    };
    bool bind_owner(const Identity& attempt);
    void retire_service(std::uintptr_t service);
    // Owner-thread adapter checks this before reading borrowed service storage.
    bool owns_active(const Identity& attempt) const;
    bool prepare(const Identity& attempt, std::uintptr_t context);
    bool submitted(std::uintptr_t context, std::int32_t result);
    bool completed(std::uintptr_t context, std::uintptr_t handle);
    std::optional<State> state(std::uintptr_t context) const;
    // A snapshot only: the native adapter must revalidate at the point of use.
    Identity cleanup_candidate(std::uintptr_t context) const;
    bool acknowledge(std::uintptr_t context, const Identity& cleaned);
private:
    struct Request {Identity attempt; State state{Submission::submitting,false,false,0};};
    bool owns(const Identity& attempt) const;
    mutable std::mutex mutex_;
    std::unordered_map<std::uintptr_t,Identity> owners_;
    std::unordered_map<std::uintptr_t,std::uint64_t> newest_generation_;
    // Keep completed contexts reserved until the enclosing SDK lifetime ends.
    std::unordered_map<std::uintptr_t,Request> requests_;
};
}
