#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <chrono>
#include <cstring>

// CrossplayProxy starts the in-game Party rejoin from the failed-connection callback (lambda_5,
// proxy 0x235f0), which runs every time the network enters the Disconnected state. A failed attempt
// enters Disconnected again, so lambda_5 resets the loss time (0x2364c) and schedules another chain of
// attempts (0x2365f) next to the one the failure callback already schedules: the 60 s window restarts
// after every failure and the chains multiply. This hook skips that path while a rejoin is running.
// A stale flag from an earlier session (vanilla never clears it on reset) is recognised by its loss time
// outside the window, so the first rejoin of a new outage is unaffected. Local: only this PC's attempts.
// Effect: the 60 s rejoin window counts from the first loss, after which PartyNetworkRejoin gives up and
// disconnects for good (vanilla kept retrying because every failure reset the loss time). Residual case
// without multiplayer_rejoin_guard: a chain that ends without a result callback can leave the flag set,
// so a new loss within 60 s of the old one starts no rejoin; the guard clears the flag on reset.
namespace rf::multiplayer_rejoin_chain {
namespace {
std::uintptr_t proxy_base;
multiplayer_event_log::Budget chain_log{16};

void skip_running_rejoin(safetyhook::Context& context) {
    // ESI = CrossPlayService; +0x278 window (ns), +0x280 loss time (steady_clock ns), +0x288 reconnecting.
    const auto service = context.esi;
    std::uint8_t reconnecting;
    std::int64_t window, loss;
    std::memcpy(&reconnecting, reinterpret_cast<const void*>(service + 0x288), 1);
    std::memcpy(&window, reinterpret_cast<const void*>(service + 0x278), 8);
    std::memcpy(&loss, reinterpret_cast<const void*>(service + 0x280), 8);
    // MSVC steady_clock is the same QueryPerformanceCounter based clock the proxy stored.
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    if (!rejoin_running(reconnecting, loss, window, now)) return;
    context.eip = proxy_base + 0x23664;   // pop esi ; epilogue
    multiplayer_event_log::write(chain_log, "multiplayer_rejoin_chain",
                                 "rejoin already running; kept the first loss time (%lld ms ago, window %lld ms)",
                                 static_cast<long long>((now - loss) / 1000000), static_cast<long long>(window / 1000000));
}
}

bool rejoin_running(std::uint8_t reconnecting, std::int64_t loss, std::int64_t window, std::int64_t now) {
    return reconnecting == 1 && window > 0 && now >= loss && now - loss < window;
}

bool supported(const BuildIdentity& identity) { return is_ee2024_proxy(identity); }

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    proxy_base = base;
    chain_log.reset();
    // lea eax,[esp+8] ; push eax  (start of the "lock == 1, no countdown" rejoin path)
    return {{"rejoin_chain_lambda5", 0x23638, {0x8d, 0x44, 0x24, 0x08, 0x50}, HookKind::mid_hook,
             reinterpret_cast<void*>(skip_running_rejoin)}};
}
}
