#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <stdexcept>

namespace rf::multiplayer_connection_deadline {
enum class Poll { outside_attempt, waiting, expired };

// The modal predicate runs synchronously, but wait_task can reenter UI work.
// A stack scope owns only an address identity, never the native window itself.
class Attempt final {
public:
    static constexpr std::uint64_t duration_ms = 30000;
    Attempt(const void* window, std::uint64_t now) noexcept
        : window_(window), started_(now), previous_(current_) { current_ = this; }
    ~Attempt() noexcept { current_ = previous_; }
    Attempt(const Attempt&) = delete;
    Attempt& operator=(const Attempt&) = delete;
    Attempt(Attempt&&) = delete;
    Attempt& operator=(Attempt&&) = delete;

    // A start callback can already be delivered while the connection check is
    // still active. Keep session retirement independent of callback delivery.
    void bind_session(std::uintptr_t service, std::wstring lobby) {
        if (!service || lobby.empty() || service_)
            throw std::logic_error("Invalid connection session binding");
        lobby_ = std::move(lobby);
        service_ = service;
    }
    bool retired() const noexcept { return retired_; }
    bool interrupted() const noexcept { return interrupted_; }
    static void interrupt_current(const void* window) noexcept {
        // A suspended outer check must not inherit an inner modal's result.
        if(current_ && current_->window_==window && !current_->retired_)
            current_->interrupted_=true;
    }
    static bool matches_session(const void* window,std::uintptr_t service,std::wstring_view lobby) noexcept {
        for (auto p=current_;p;p=p->previous_)
            if (p->window_==window) return !p->retired_ && service && p->service_==service && p->lobby_==lobby;
        return false;
    }
    static bool retired_for(const void* window) noexcept {
        if (!window) return false;
        for (auto p=current_; p; p=p->previous_)
            if (p->window_==window) return p->retired_;
        return false;
    }
    static void retire_window(const void* window) noexcept {
        if (!window) return;
        for (auto p=current_; p; p=p->previous_)
            if (p->window_==window) p->retired_=true;
    }
    static void retire_service(std::uintptr_t service) noexcept {
        if (!service) return;
        for (auto p=current_; p; p=p->previous_)
            if (p->service_==service) p->retired_=true;
    }
    static void retire_lobby(std::uintptr_t service, std::wstring_view lobby) noexcept {
        if (!service || lobby.empty()) return;
        // Unlike polling, retirement reaches suspended outer scopes. Leaving
        // an old lobby ID must not retire another lobby on the same service.
        for (auto p=current_; p; p=p->previous_)
            if (p->service_==service && p->lobby_==lobby) p->retired_=true;
    }

    static Poll poll(const void* window, std::uint64_t now) noexcept {
        // Do not search ancestor scopes: a callback from a suspended outer dialog
        // must not change that dialog while another attempt owns execution.
        if (!window || !current_ || current_->window_ != window)
            return Poll::outside_attempt;
        return now - current_->started_ >= duration_ms ? Poll::expired : Poll::waiting;
    }
private:
    // These events are supplied on the owning UI thread; no game objects owned.
    std::uintptr_t service_{};
    std::wstring lobby_;
    bool retired_{};
    bool interrupted_{};
    const void* window_;
    std::uint64_t started_;
    Attempt* previous_;
    inline static thread_local Attempt* current_ = nullptr;
};
}
