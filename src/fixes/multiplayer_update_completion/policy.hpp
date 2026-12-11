#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>

namespace rf::multiplayer_update_completion {
enum class Action { wait, deliver, discard, already_finished };
struct Decision {
    Action action;
    std::int32_t result{};
};

// A fresh object represents each lobby incarnation, even when ID/handle are reused.
// The native adapter must invalidate it before forwarding Leave/Stop/Clear.
class Epoch {
public:
    Epoch() = default;
    Epoch(const Epoch&) = delete;
    Epoch& operator=(const Epoch&) = delete;
    void invalidate() noexcept { active_ = false; }
    bool active() const noexcept { return active_; }
private:
    bool active_{true};
};

// The adapter supplies an ordinal by observing EVERY native counter increment.
// Never infer an epoch or a 64-bit ordinal from a raw 32-bit comparison alone.
inline std::optional<std::uint64_t> published_ordinal(
    std::uint64_t issued, std::uint32_t observed) noexcept {
    constexpr std::uint64_t half_range = std::uint64_t{1} << 31;
    // Beyond this bound a raw observation is no longer unambiguous in this epoch.
    if (issued >= half_range) return std::nullopt;
    if (observed > issued) return std::nullopt;
    return observed;
}

class Pending {
public:
    Pending(std::shared_ptr<Epoch> epoch, std::uint64_t expected,
            std::uint64_t deadline, std::int32_t timeout_result)
        : epoch_(std::move(epoch)), expected_(expected), deadline_(deadline),
          timeout_result_(timeout_result) {
        if (!epoch_ || timeout_result_ >= 0)
            throw std::invalid_argument("update completion requires epoch and failure timeout");
    }
    Pending(const Pending&) = delete;
    Pending& operator=(const Pending&) = delete;
    bool current_in(const std::shared_ptr<Epoch>& current) const noexcept {
        return !finished_ && epoch_ == current && epoch_->active();
    }

    // Capture each request's own result; a later success must not overwrite it.
    Decision completed(std::int32_t dispatcher_result, std::optional<std::int32_t> sdk_result,
                       const std::shared_ptr<Epoch>& current,
                       std::optional<std::uint64_t> published, std::uint64_t now) {
        if (finished_) return {Action::already_finished};
        if (result_) return poll(current, published, now);
        if (dispatcher_result < 0) result_ = dispatcher_result;
        else if (sdk_result) result_ = *sdk_result;
        else throw std::invalid_argument("successful dispatch requires an SDK result");
        return poll(current, published, now);
    }

    Decision poll(const std::shared_ptr<Epoch>& current,
                  std::optional<std::uint64_t> published, std::uint64_t now) {
        if (finished_) return {Action::already_finished};
        if (!epoch_->active() || current != epoch_) return finish(Action::discard, 0);
        if (!result_) return {Action::wait}; // Dispatcher still owns its timeout.
        if (*result_ < 0) return finish(Action::deliver, *result_);
        // State publication and service completion may arrive in either order.
        // Newer state is valid only after the adapter proved the same epoch.
        if (published && *published >= expected_) return finish(Action::deliver, *result_);
        if (now >= deadline_) return finish(Action::deliver, timeout_result_);
        return {Action::wait};
    }
private:
    Decision finish(Action action, std::int32_t result) noexcept {
        finished_ = true; // Commit before the adapter invokes arbitrary game code.
        return {action, result};
    }
    std::shared_ptr<Epoch> epoch_;
    std::uint64_t expected_, deadline_;
    std::int32_t timeout_result_;
    std::optional<std::int32_t> result_;
    bool finished_{};
};
}
