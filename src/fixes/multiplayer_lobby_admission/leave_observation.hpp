#pragma once
#include "../multiplayer_creation_attempt/registry.hpp"
#include <utility>
namespace rf::multiplayer_lobby_admission {
// Used by LeaveScope around one observed Join failure notification.
// Submission operations belong to one dispatch thread; retire may run on another thread.
// A handle alone is not an attempt identity.
// Caller must observe every relevant SDK submission in the window and retire on owner death.
// This records submission only; accepted does not mean LeaveCompleted or local cleanup.
class LeaveObservation {
public:
    using Identity = multiplayer_creation_attempt::Identity;
    enum class State { none, entered, accepted, rejected, unknown, fallback_claimed };
    explicit LeaveObservation(Identity attempt) : attempt_(std::move(attempt)) {}
    LeaveObservation(const LeaveObservation&)=delete;
    LeaveObservation& operator=(const LeaveObservation&)=delete;
    State state() const noexcept { return state_; }
    void retire() noexcept { retired_=true; }
    bool claim_fallback(const Identity& current) noexcept {
        if(!matches(current) || state_!=State::none)return false;
        // Claim before calling out: a reentrant error handler is not a second attempt.
        state_=State::fallback_claimed;
        return true;
    }
    template<class Call>
    std::int32_t invoke(const Identity& current,std::uintptr_t proxy,
                        std::uintptr_t handle,std::uintptr_t context,Call&& call) {
        const bool match=matches(current) && proxy==attempt_->service+0x2c8
                         && handle==attempt_->handle();
        const bool first=match && state_==State::none && context;
        if(match)state_=first?State::entered:State::unknown;
        try {
            const std::int32_t result=std::forward<Call>(call)();
            // Nested matching calls invalidate single-submission attribution permanently.
            if(first && state_==State::entered)
                state_=result<0?State::rejected:State::accepted;
            return result;
        }catch(...) {
            if(match)state_=State::unknown;
            throw;
        }
    }
private:
    bool matches(const Identity& current) const noexcept {
        return !retired_.load() && attempt_ && current==attempt_ && attempt_->generation
               && attempt_->service && attempt_->handle();
    }
    Identity attempt_;
    State state_=State::none;
    std::atomic<bool> retired_{false};
};
}
