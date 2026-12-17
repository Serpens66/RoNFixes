// Game-backed test for multiplayer_stall_guard. Loads the supported CrossplayNetLib.dll and calls the
// original CrossplayNetLibSys::check_pulse (RVA 0x1a2e0) repeatedly on one synthetic system object with a
// redirected clock, without and with the fix (also together with multiplayer_tick_wrap). A test-only
// hook at 0x1a62c records the native timeout list and skips its teardown path.
#include "fixes/multiplayer_stall_guard/module.hpp"
#include "fixes/multiplayer_tick_wrap/module.hpp"
#include "fixes/multiplayer_event_log.hpp"
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <optional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using byte = unsigned char;
byte* net;
std::uint32_t clock_value;
int allow = 0x40;
int timed_out_count;
bool remote_timed_out;
bool local_timed_out;
std::vector<std::string> events;
void capture(std::string_view line) noexcept { try { events.emplace_back(line); } catch (...) {} }

void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }
template<class T> T& field(void* p, unsigned offset) { return *reinterpret_cast<T*>(static_cast<byte*>(p) + offset); }
ULONGLONG __stdcall clock_now() { return clock_value; }
BOOL __stdcall offline(LPDWORD flags, DWORD) { if (flags) *flags = 0; return FALSE; }
int __fastcall status(void*, void*) { return 2; }
int __fastcall allow_timeout(void*, void*) { return allow; }
void __fastcall timeout_log(void*, void*, void*, int) {}
void __fastcall log_line(void*, void*, void*) {}

void record_timeouts(safetyhook::Context& context) {
    timed_out_count = static_cast<int>(context.edi);
    remote_timed_out = false;
    local_timed_out = false;
    const auto* indices = *reinterpret_cast<std::uint32_t* const*>(context.ebp - 0x68);
    for (int i = 0; i < timed_out_count; ++i) { remote_timed_out |= indices[i] == 1; local_timed_out |= indices[i] == 0; }
    context.eip = reinterpret_cast<std::uintptr_t>(net) + 0x1a854;
}

void redirect_import(unsigned rva, void* target) {
    DWORD old{};
    check(VirtualProtect(net + rva, 4, PAGE_READWRITE, &old) != 0, "unprotect import");
    field<void*>(net, rva) = target;
    check(VirtualProtect(net + rva, 4, old, &old) != 0, "protect import");
}

struct World {
    alignas(16) byte sys[0x400]{};
    alignas(16) byte players[2][0xac]{};
};

void setup(World& w, void** vtable, void* service) {
    std::memset(&w, 0, sizeof w);
    field<void**>(w.sys, 0) = vtable;
    field<unsigned>(w.sys, 4) = 2;
    for (unsigned i = 0; i < 2; ++i) {
        field<void*>(w.players[i], 0) = net + 0x77c98;
        field<unsigned>(w.players[i], 0x20) = i == 0 ? 4u : 0u;
        field<void*>(w.sys, 8 + 4 * i) = w.players[i];
    }
    field<void*>(w.sys, 0x28) = w.players[0];
    field<unsigned>(w.sys, 0x58) = 0x40;
    field<void*>(w.sys, 0xcc) = service;
    field<unsigned>(w.sys, 0x26c) = 20000;
}

// One frame: own pulse refreshed by loopback and this+0x2DC = own_send (default now, as after the native
// send at 0x1A345; an older value within 4 s causes no send), then check_pulse. Returns: -1 checks skipped.
int frame(World& w, std::uint32_t now, std::uint32_t remote_pulse, std::optional<std::uint32_t> own_send = {}) {
    clock_value = now;
    field<unsigned>(w.players[0], 0xa0) = now;
    field<unsigned>(w.players[1], 0xa0) = remote_pulse;
    field<unsigned>(w.sys, 0x2dc) = own_send.value_or(now);
    timed_out_count = -1;
    remote_timed_out = false;
    reinterpret_cast<void(__thiscall*)(void*)>(net + 0x1a2e0)(w.sys);
    return timed_out_count < 0 ? -1 : (remote_timed_out ? 1 : 0);
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 2, "usage: RoNFixesStallGuardTests <CrossplayNetLib.dll>");
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        const auto path = std::filesystem::canonical(argv[1]);
        const auto identity = rf::inspect_binary(path);
        check(rf::multiplayer_stall_guard::supported(identity), "NetLib identity");
        net = reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));
        check(net != nullptr, "load NetLib");
        redirect_import(0x6f050, reinterpret_cast<void*>(clock_now));
        redirect_import(0x6f198, reinterpret_cast<void*>(offline));   // deterministic WinINet "offline"
        static void* vtable[0x100];
        std::memcpy(vtable, net + 0x7637c, sizeof vtable);
        vtable[0x4c / 4] = reinterpret_cast<void*>(allow_timeout);
        vtable[0xb4 / 4] = reinterpret_cast<void*>(log_line);
        vtable[0xb8 / 4] = reinterpret_cast<void*>(timeout_log);
        static void* service_table[8]{};
        service_table[7] = reinterpret_cast<void*>(status);
        static void* service = service_table;

        check(std::memcmp(net + 0x1a36b, "\x80\xbe\x40\x03\x00\x00\x00", 7) == 0, "continuation 0x1a36b");
        check(std::memcmp(net + 0x1a88a, "\x5b", 1) == 0, "native skip exit 0x1a88a pops EBX");

        rf::HookManager hooks(net, identity.image_size);
        hooks.install("test_record_timeouts", std::vector<rf::HookRequest>{
            {"record_timeouts", 0x1a62c, {0x33, 0xdb, 0x85, 0xff, 0x0f, 0x8e, 0x1e, 0x02, 0x00, 0x00},
             rf::HookKind::mid_hook, reinterpret_cast<void*>(record_timeouts)}});
        const auto fix = rf::multiplayer_stall_guard::hooks_at(reinterpret_cast<std::uintptr_t>(net));
        unsigned passed = 0;
        constexpr std::uint32_t t0 = 0xffffffffu - 10000;   // the 25 s stall crosses the tick rollover
        for (int variant = 0; variant < 3; ++variant) {
            if (variant == 1) hooks.install("stall_guard", fix);
            if (variant == 2) hooks.install("tick_wrap", rf::multiplayer_tick_wrap::hooks_at(reinterpret_cast<std::uintptr_t>(net)));
            const bool fixed = variant != 0;
            const std::string tag = fixed ? " (fixed)" : " (vanilla)";
            if (variant == 0) {
                // Vanilla compares unsigned without tick_wrap; use a stall without rollover.
                World w; setup(w, vtable, &service);
                check(frame(w, 100000, 99000) == 0, "before stall" + tag);
                check(frame(w, 125000, 100000) == 1, "first frame after 25 s stall removes the peer" + tag);
                ++passed; continue;
            }
            const std::uint32_t base = variant == 2 ? t0 : 100000;
            // process_all calls check_pulse once per message before Tick delivers new ones: model a 15 s
            // stall (shorter than the 20 s timeout) followed by several calls without any delivery, then the
            // queued pulse arrives. frame() writes the remote pulse each call, so pass the value it has.
            World w; setup(w, vtable, &service);
            rf::multiplayer_event_log::set_sink_for_testing(capture);
            events.clear();
            check(frame(w, base, base - 1000) == 0, "before stall" + tag);
            const auto shifted = base - 1000 + 15000;   // remote pulse moved forward by the stall
            check(frame(w, base + 15000, field<unsigned>(w.players[1], 0xa0)) == 0, "first call after the stall keeps the peer" + tag);
            check(field<unsigned>(w.players[1], 0xa0) == shifted, "last pulse moved by the stall" + tag);
            check(events.size() == 1 && events[0].starts_with("multiplayer_stall_guard: local stall gap_ms=15000; moved 1 last pulses tick_ms="),
                  "one event line for the stall" + tag + (events.empty() ? std::string() : ": " + events[0]));
            for (unsigned call = 1; call <= 5; ++call)
                check(frame(w, base + 15000 + call, field<unsigned>(w.players[1], 0xa0)) == 0, "repeated calls before Tick keep the peer" + tag);
            check(frame(w, base + 15016, base + 15010) == 0, "delivered pulse" + tag);
            check(events.size() == 1, "no event lines for short gaps" + tag);
            rf::multiplayer_event_log::set_sink_for_testing(nullptr);
            // A peer that really went silent keeps its pre-stall age and is removed at its native deadline.
            World s; setup(s, vtable, &service);
            check(frame(s, base, base - 1000) == 0, "silent: before" + tag);
            check(frame(s, base + 15000, field<unsigned>(s.players[1], 0xa0)) == 0, "silent: stall call" + tag);
            // Regular calls every 100 ms (as in the game loop) until the native deadline.
            std::uint32_t removed_at = 0;
            for (std::uint32_t at = base + 15100; at <= base + 15000 + 21000 && !removed_at; at += 100)
                if (frame(s, at, field<unsigned>(s.players[1], 0xa0)) == 1) removed_at = at;
            const auto age = removed_at - (base + 14000);
            check(removed_at != 0 && age > 20000 && age <= 20100, "silent: removed at its native deadline (age " + std::to_string(age) + ")" + tag);
            // Short gaps do not change anything.
            World g; setup(g, vtable, &service);
            check(frame(g, base, base - 1000) == 0 && frame(g, base + 2500, base - 21000) == 1, "short gap keeps native timeout" + tag);
            // A running offline check keeps its progress and moves by the stall.
            World o; setup(o, vtable, &service);
            check(frame(o, base, base - 1000) == 0, "offline: before" + tag);
            field<byte>(o.sys, 0x340) = 1;
            field<unsigned>(o.sys, 0x344) = base - 1000;
            field<unsigned>(o.sys, 0x34c) = base + 20000;   // no WinINet query in these calls
            field<byte>(o.sys, 0x354) = 1;
            check(frame(o, base + 20000, field<unsigned>(o.players[1], 0xa0)) == 0 && field<unsigned>(o.sys, 0x344) == base + 19000,
                  "offline check start moved by the stall" + tag);
            check(field<int>(o.sys, 0x30) != 2, "no self removal after the stall" + tag);
            // Stall longer than the peer timeout: the peers heard no pulse for longer than their timeout and
            // removed this PC. No shift; the native check removes the stale peer at once, as in vanilla.
            World l; setup(l, vtable, &service);
            check(frame(l, base, base - 1000) == 0, "long stall: before" + tag);
            rf::multiplayer_event_log::set_sink_for_testing(capture);
            events.clear();
            // The own player stays: in the game the post-stall send refreshes it by synchronous loopback before
            // the gate (frame() models that); this checks that the hook does not touch it.
            check(frame(l, base + 25000, field<unsigned>(l.players[1], 0xa0)) == 1 && !local_timed_out,
                  "long stall: stale peer removed natively, own player kept" + tag);
            check(field<unsigned>(l.players[1], 0xa0) == base + 25000 - 20000 - 1, "long stall: remote marked expired, not shifted" + tag);
            check(field<unsigned>(l.players[0], 0xa0) == base + 25000, "long stall: own pulse untouched" + tag);
            check(events.size() == 1 && events[0].find("exceeds the peer timeout") != std::string::npos,
                  "long stall: event line" + tag + (events.empty() ? std::string() : ": " + events[0]));
            // Stall below the timeout, but the last own pulse went out 3.5 s before it: the silence (20.5 s)
            // exceeds the timeout, so the peers removed this PC, while the peer's own age here (17.5 s) is
            // still below it. The peer must be removed anyway, or this PC would wait for it for good.
            World x; setup(x, vtable, &service);
            check(frame(x, base, base - 500, base - 3500) == 0, "window: before, last own send 3.5 s ago" + tag);
            check(frame(x, base + 17000, field<unsigned>(x.players[1], 0xa0)) == 1 && !local_timed_out,
                  "window: peer removed although its own age is below the timeout" + tag);
            // Boundary: silence exactly at the timeout still counts as kept by the peers (native uses '>').
            World m; setup(m, vtable, &service);
            check(frame(m, base, base - 1000) == 0, "boundary stall: before" + tag);
            check(frame(m, base + 20000, field<unsigned>(m.players[1], 0xa0)) == 0, "boundary stall: shifted, nobody removed" + tag);
            rf::multiplayer_event_log::set_sink_for_testing(nullptr);
            // Timeouts disabled natively stay disabled.
            World d; setup(d, vtable, &service);
            allow = 0;
            check(frame(d, base, base - 1000) == -1 && frame(d, base + 25000, base) == -1, "disabled timeouts" + tag);
            allow = 0x40;
            check(frame(d, base + 50000, base + 49000) == 0, "first enabled frame" + tag);
            check(field<unsigned>(d.players[1], 0xa0) == base + 49000, "no cross-interval shift" + tag);

            // Exercise the real setter without a single intervening check_pulse.
            auto set_allow = reinterpret_cast<void(__thiscall*)(void*, int)>(net + 0x1bc20);
            for (const unsigned delay : {15000u, 61000u, 120000u}) {
                World load; setup(load, vtable, &service);
                field<unsigned>(load.sys, 0x26c) = 60000;
                check(frame(load, base, base - 500) == 0, "before loading" + tag);
                set_allow(load.sys, 0);
                clock_value = base + delay;
                set_allow(load.sys, 1);
                const auto grace = field<unsigned>(load.players[1], 0xa0);
                check(grace == clock_value + 20000, "native grace" + tag);
                check(frame(load, base + delay, grace) == 0 && field<unsigned>(load.players[1], 0xa0) == grace,
                      "preserve native grace after load" + tag);
                // A second stall starts inside the grace interval.
                check(frame(load, base + delay + 61000, grace) == 0 && field<unsigned>(load.players[1], 0xa0) == grace,
                      "grace retained through next stall" + tag);
                ++passed;
            }
            World refresh; setup(refresh, vtable, &service);
            check(frame(refresh, base, base - 500) == 0, "before fresh pulse" + tag);
            for (const unsigned delay : {15000u, 61000u}) {
                const auto fresh = base + delay - 300;
                check(frame(refresh, base + delay, fresh) == 0 && field<unsigned>(refresh.players[1], 0xa0) == fresh,
                      "fresh pulse retained" + tag);
            }
            // Prove setter invalidation separately from the fresh stamp guard.
            World reset; setup(reset, vtable, &service);
            check(frame(reset, base, base - 500) == 0, "before setter" + tag);
            set_allow(reset.sys, 1);
            check(frame(reset, base + 15000, base - 500) == 0 &&
                  field<unsigned>(reset.players[1], 0xa0) == base - 500, "setter resets baseline" + tag);
            World empty; setup(empty, vtable, &service);
            check(frame(empty, base, base - 500) == 0, "before negative count" + tag);
            field<int>(empty.sys, 4) = -1;
            check(frame(empty, base + 15000, base - 500) == 0 &&
                  field<unsigned>(empty.players[1], 0xa0) == base - 500, "ignore inactive slots" + tag);
            passed += 13;
        }
        hooks.remove("tick_wrap");
        hooks.remove("stall_guard");
        for (const auto& hook : fix)
            check(std::memcmp(net + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "restored " + hook.name);
        hooks.remove("test_record_timeouts");
        check(hooks.count() == 0, "all hooks removed");
        std::cout << "PASS " << passed << " original check_pulse sequences (vanilla, fix, fix with tick_wrap); no game/network\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
