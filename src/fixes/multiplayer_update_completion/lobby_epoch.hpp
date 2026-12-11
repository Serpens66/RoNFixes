#pragma once
#include "policy.hpp"
#include <limits>

namespace rf::multiplayer_update_completion {
// One instance per observed Qloc construction; never attach to an existing object.
// Native hooks supply every increment/reset and distinguish game from chat.
class LobbyEpoch {
public:
    struct Attempt { std::shared_ptr<Epoch> epoch; };
    LobbyEpoch() = default;
    LobbyEpoch(const LobbyEpoch&) = delete;
    LobbyEpoch& operator=(const LobbyEpoch&) = delete;
    Attempt begin_game() {
        retire();
        current_ = std::make_shared<Epoch>();
        handle_ = 0;
        return {current_};
    }
    // An obsolete return must not bind its handle to a reentrant newer attempt.
    bool returned(const Attempt& attempt, std::int32_t status, std::uintptr_t handle) {
        if (!attempt.epoch || attempt.epoch != current_ || !current_->active()) return false;
        if (status < 0) { retire(); handle_ = 0; return true; }
        if (!handle) throw std::logic_error("successful lobby creation has no handle");
        handle_ = handle;
        return true;
    }
    void increment(std::uint32_t native_after) {
        if (issued_ == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("member version history exhausted");
        auto next = issued_ + 1;
        if (static_cast<std::uint32_t>(next) != native_after)
            throw std::logic_error("unobserved native member version change");
        issued_ = next;
    }
    // Mirror the native GAME branch comparison, including null==null. Call before
    // ClearLobbyData; acknowledge the counter reset only after normal return.
    std::optional<Attempt> clearing(std::uintptr_t argument, std::uintptr_t native_game_handle) {
        if (argument != native_game_handle) return std::nullopt;
        retire();
        handle_ = 0;
        return Attempt{current_};
    }
    void cleared_game(const Attempt& clearing, std::uint32_t native_after) {
        if (clearing.epoch != current_)
            throw std::logic_error("lobby changed during native clear");
        if (native_after != 0) throw std::logic_error("incomplete native lobby clear");
        issued_ = 0;
    }
    void retire() noexcept { if (current_) current_->invalidate(); }
    std::shared_ptr<Epoch> current() const noexcept { return current_; }
    std::uintptr_t handle() const noexcept { return handle_; }
    std::uint64_t issued() const noexcept { return issued_; }
    std::optional<std::uint64_t> published(std::uint32_t native_value) const noexcept {
        if (!current_ || !current_->active() || !handle_) return std::nullopt;
        return published_ordinal(issued_, native_value);
    }
private:
    std::shared_ptr<Epoch> current_;
    std::uintptr_t handle_{};
    std::uint64_t issued_{};
};
}
