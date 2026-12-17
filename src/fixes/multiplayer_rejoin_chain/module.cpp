#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <cstring>
#include <mutex>

namespace rf::multiplayer_rejoin_chain {
namespace {
std::uintptr_t proxy_base, native_rejoin, cleanup;
multiplayer_event_log::Budget chain_log{16};
Outage outage;
std::mutex outage_mutex;

template<class T> T read(std::uintptr_t address) noexcept {
    T value;
    std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof value);
    return value;
}

Connection current(std::uintptr_t service) noexcept {
    return {service, read<std::uintptr_t>(service + 0x208), read<std::uintptr_t>(service + 0x20c),
            read<std::uintptr_t>(service + 0x734)};
}

void disconnected(safetyhook::Context& c) {
    // The proxy can announce Disconnected again even after the last failed result.
    // Keep ownership through native timeout cleanup until success or connection retirement.
    bool first;
    {
        std::scoped_lock lock(outage_mutex);
        first = outage.begin(current(c.esi));
    }
    if (!first) {
        c.eip = proxy_base + 0x23664;
        multiplayer_event_log::write(chain_log, "multiplayer_rejoin_chain", "kept first loss time");
    }
}

void completed(safetyhook::Context& c) { std::scoped_lock lock(outage_mutex); outage.reset(c.edi); }
void stopping(safetyhook::Context& c) { std::scoped_lock lock(outage_mutex); outage.reset(c.esi); }
void resetting(safetyhook::Context& c) { std::scoped_lock lock(outage_mutex); outage.reset(c.ecx - 0x208); }

void before_schedule(safetyhook::Context& c) {
    // The original unsigned low-word comparison accepts equality. At this point
    // both timestamps are still intact and no scheduler objects have been built.
    if (read<std::int64_t>(c.ebp - 0x30) >= read<std::int64_t>(c.ebp - 0x38))
        c.eip = proxy_base + 0x1facb;
}

// Run native timeout cleanup outside the mid-hook callback, on the original
// retry frame. No Join arguments were pushed. The proxy still owns the result
// callable, so return through its normal destruction path.
__declspec(naked) void expire() {
    __asm {
        mov ecx, [edi+4]
        call dword ptr [native_rejoin]
        jmp dword ptr [cleanup]
    }
}

void before_join(safetyhook::Context& c) {
    const auto service = read<std::uintptr_t>(c.edi + 4);
    bool active;
    {
        std::scoped_lock lock(outage_mutex);
        active = outage.matches(current(service));
    }
    if (!active || !read<std::uint8_t>(service + 0x288)) {
        c.eip = cleanup;
        return;
    }
    // Read the same steady clock as the scheduler, including its rounding.
    std::int64_t now{};
    reinterpret_cast<std::int64_t* (__cdecl*)(std::int64_t*)>(proxy_base + 0x129c0)(&now);
    if (!can_start(read<std::int64_t>(service + 0x280), read<std::int64_t>(service + 0x278), now)) {
        c.eip = reinterpret_cast<std::uintptr_t>(expire);
        multiplayer_event_log::write(chain_log, "multiplayer_rejoin_chain", "queued retry reached deadline");
    }
}
}

bool supported(const BuildIdentity& identity) { return is_ee2024_proxy(identity); }

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    proxy_base = base;
    native_rejoin = base + 0x1fa40;
    cleanup = base + 0x23348;
    outage = {};
    chain_log.reset();
    return {
        {"rejoin_chain_lambda5", 0x23638, {0x8d,0x44,0x24,0x08,0x50}, HookKind::mid_hook, reinterpret_cast<void*>(disconnected)},
        {"rejoin_chain_schedule", 0x1fb89, {0x8d,0x45,0x98,0xc7,0x45,0xd0,0x0a,0,0,0}, HookKind::mid_hook, reinterpret_cast<void*>(before_schedule)},
        {"rejoin_chain_submit", 0x23335, {0x8b,0x47,0x04,0x8d,0x55,0xc8}, HookKind::mid_hook, reinterpret_cast<void*>(before_join)},
        {"rejoin_chain_success", 0x1fcb2, {0xc6,0x87,0x88,0x02,0,0,0}, HookKind::mid_hook, reinterpret_cast<void*>(completed)},
        {"rejoin_chain_stop", 0x14d8e, {0x83,0xc8,0xff,0x8b,0xbe,0x0c,0x02,0,0}, HookKind::mid_hook, reinterpret_cast<void*>(stopping)},
        {"rejoin_chain_reset", 0x203ba, {0x8b,0x39,0x85,0xff,0x0f,0x84,0x86,0,0,0}, HookKind::mid_hook, reinterpret_cast<void*>(resetting)}
    };
}
}
