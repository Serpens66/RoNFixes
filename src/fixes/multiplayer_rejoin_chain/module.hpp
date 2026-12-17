#pragma once
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include <cstdint>

namespace rf::multiplayer_rejoin_chain {
struct Connection {
    std::uintptr_t service{}, client{}, control{}, lobby{};
    bool operator==(const Connection&) const = default;
};

// The proxy has one CrossPlayService and serializes its connection callbacks.
// Retain only identity values. Reset and Stop invalidate even reused addresses.
struct Outage {
    Connection owner{};
    bool matches(Connection c) const noexcept { return c.service && c.client && owner == c; }
    bool begin(Connection c) noexcept {
        if (matches(c)) return false;
        owner = c;
        return true;
    }
    void reset(std::uintptr_t service) noexcept { if (owner.service == service) owner = {}; }
};

inline bool can_start(std::int64_t loss, std::int64_t window, std::int64_t now) noexcept {
    return window > 0 && now >= loss && static_cast<std::uint64_t>(now) - static_cast<std::uint64_t>(loss)
        < static_cast<std::uint64_t>(window);
}
bool supported(const BuildIdentity& identity);
std::vector<HookRequest> hooks_at(std::uintptr_t proxy_base);
}
