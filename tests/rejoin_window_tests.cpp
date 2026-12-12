// Game-backed test for multiplayer_rejoin_window and multiplayer_rejoin_cache.
// NetLib: runs the original CrossplayNetLibSys::check_pulse (RVA 0x1a2e0) on a synthetic system
// object with redirected clock and WinINet imports, without and with the fix, and applies the
// timeout to a current object through the native setter. A test-only hook at 0x1a62c records the
// native timeout list and skips its teardown path. Proxy: checks both cache sites, installs and
// removes the hooks. No game, Party or network code beyond check_pulse and set_time_out runs.
#include "fixes/multiplayer_rejoin_window/module.hpp"
#include "fixes/multiplayer_offline_check/module.hpp"
#include "fixes/multiplayer_tick_wrap/module.hpp"
#include "fixes/multiplayer_stall_guard/module.hpp"
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using byte = unsigned char;
namespace rw = rf::multiplayer_rejoin_window;
byte* net;
std::uint32_t clock_value;
int timed_out_count;
bool local_timed_out, remote_timed_out;

void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }
template<class T> T& field(void* p, unsigned offset) { return *reinterpret_cast<T*>(static_cast<byte*>(p) + offset); }
LONG WINAPI report_exception(EXCEPTION_POINTERS* p) {
    const auto address = reinterpret_cast<std::uintptr_t>(p->ExceptionRecord->ExceptionAddress);
    std::cerr << "EXCEPTION code=" << std::hex << p->ExceptionRecord->ExceptionCode
              << " net_rva=" << (address - reinterpret_cast<std::uintptr_t>(net)) << std::dec << '\n';
    return EXCEPTION_EXECUTE_HANDLER;
}

ULONGLONG __stdcall clock_now() { return clock_value; }
BOOL __stdcall offline(LPDWORD flags, DWORD) { if (flags) *flags = 0; return FALSE; }
int __fastcall status(void*, void*) { return 2; }
int __fastcall allow_timeout(void*, void*) { return 0x40; }
void __fastcall log_line(void*, void*, void*) {}

void record_timeouts(safetyhook::Context& context) {
    timed_out_count = static_cast<int>(context.edi);
    local_timed_out = remote_timed_out = false;
    const auto* indices = *reinterpret_cast<std::uint32_t* const*>(context.ebp - 0x68);
    for (int i = 0; i < timed_out_count; ++i) (indices[i] == 0 ? local_timed_out : remote_timed_out) = true;
    context.eip = reinterpret_cast<std::uintptr_t>(net) + 0x1a854;
}

void redirect_import(unsigned rva, void* target) {
    DWORD old{};
    check(VirtualProtect(net + rva, 4, PAGE_READWRITE, &old) != 0, "unprotect import");
    field<void*>(net, rva) = target;
    check(VirtualProtect(net + rva, 4, old, &old) != 0, "protect import");
}

bool bytes(const byte* base, std::uint32_t rva, std::initializer_list<byte> expected) {
    return std::memcmp(base + rva, std::data(expected), expected.size()) == 0;
}

struct Pulse { int state; float progress; bool self_drop; bool peer_drop; };

Pulse run(void** vtable, void* service, std::uint32_t timeout, std::uint32_t offline_elapsed, std::uint32_t peer_silence) {
    constexpr std::uint32_t now = 1000000;
    alignas(16) byte sys[0x400]{};
    alignas(16) byte players[2][0xac]{};
    field<void**>(sys, 0) = vtable;
    field<unsigned>(sys, 4) = 2;
    auto* player_vtable = reinterpret_cast<void*>(net + 0x77c98);
    for (unsigned i = 0; i < 2; ++i) {
        field<void*>(players[i], 0) = player_vtable;
        field<unsigned>(players[i], 0x20) = i == 0 ? 4u : 0u;   // slot 0 is local
        field<void*>(sys, 8 + 4 * i) = players[i];
    }
    field<unsigned>(players[0], 0xa0) = now;
    field<unsigned>(players[1], 0xa0) = now - peer_silence;
    field<void*>(sys, 0x28) = players[0];
    field<unsigned>(sys, 0x58) = 0x40;
    field<void*>(sys, 0xcc) = service;
    field<unsigned>(sys, 0x26c) = timeout;
    field<unsigned>(sys, 0x2dc) = now;                            // no pulse send in this call
    field<byte>(sys, 0x340) = 1;                                  // offline check running
    field<unsigned>(sys, 0x344) = now - offline_elapsed;
    field<unsigned>(sys, 0x34c) = now - 1000;                     // no WinINet query in this call
    field<byte>(sys, 0x354) = 0;                                  // last query reported offline
    clock_value = now;
    timed_out_count = -1;
    reinterpret_cast<void(__thiscall*)(void*)>(net + 0x1a2e0)(sys);
    check(timed_out_count >= 0, "native timeout list not reached");
    return {field<int>(sys, 0x30), field<float>(sys, 0x34), local_timed_out, remote_timed_out};
}

void net_tests(const std::filesystem::path& path) {
    const auto identity = rf::inspect_binary(path);
    check(rw::supported_net(identity), "NetLib identity");
    net = reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));
    check(net != nullptr, "load NetLib");
    redirect_import(0x6f050, reinterpret_cast<void*>(clock_now));
    redirect_import(0x6f198, reinterpret_cast<void*>(offline));
    static void* vtable[0x100];
    std::memcpy(vtable, net + 0x7637c, sizeof vtable);
    vtable[0x4c / 4] = reinterpret_cast<void*>(allow_timeout);
    vtable[0xb4 / 4] = reinterpret_cast<void*>(log_line);
    static void* service_table[8]{};
    service_table[7] = reinterpret_cast<void*>(status);
    static void* service = service_table;

    // Continuations must start at the next native instruction.
    check(bytes(net, 0x14fc5, {0xc7, 0x87, 0x70, 0x02}), "constructor continuation");
    check(bytes(net, 0x1588e, {0xc7, 0x46, 0x04, 0x00}), "close continuation");
    check(bytes(net, 0x1a481, {0xc7, 0x46, 0x30, 0x02}) && bytes(net, 0x1a48a, {0x3d, 0xe8, 0x03, 0x00, 0x00}), "offline window branches");
    check(bytes(net, 0x1a4c6, {0x83, 0xc8, 0xff}), "progress continuation");
    check(bytes(net, 0x149b0, {0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0x89, 0x81, 0x6c, 0x02, 0x00, 0x00}), "native set_time_out");

    rf::HookManager hooks(net, identity.image_size);
    hooks.install("test_record_timeouts", std::vector<rf::HookRequest>{
        {"record_timeouts", 0x1a62c, {0x33, 0xdb, 0x85, 0xff, 0x0f, 0x8e, 0x1e, 0x02, 0x00, 0x00},
         rf::HookKind::mid_hook, reinterpret_cast<void*>(record_timeouts)}});
    const auto fix = rw::net_hooks_at(reinterpret_cast<std::uintptr_t>(net));

    struct Case { const char* name; std::uint32_t offline_elapsed, peer_silence;
                  int vanilla_state; bool vanilla_self, vanilla_peer; int fixed_state; bool fixed_self, fixed_peer; };
    const Case cases[]{
        {"5 s offline check", 5000, 3000, 1, false, false, 1, false, false},
        {"16 s offline check (vanilla self drop)", 16000, 3000, 2, true, false, 1, false, false},
        {"56 s offline check (real outage)", 56000, 3000, 2, true, false, 2, true, false},
        {"peer silent 30 s", 5000, 30000, 1, false, true, 1, false, false},
        {"peer silent 61 s", 5000, 61000, 1, false, true, 1, false, true},
    };
    unsigned passed = 0;
    for (int variant = 0; variant < 3; ++variant) {
        if (variant == 1) {
            bool failed = false;
            try { hooks.install_test_failure("rejoin_window", fix, 2); } catch (const std::exception&) { failed = true; }
            check(failed && bytes(net, 0x1a47a, {0x3d, 0x98, 0x3a, 0x00, 0x00, 0x76, 0x09}), "failed install rolled back");
            hooks.install("rejoin_window", fix);
        }
        if (variant == 2) {
            hooks.install("tick_wrap", rf::multiplayer_tick_wrap::hooks_at(reinterpret_cast<std::uintptr_t>(net)));
            hooks.install("offline_check", rf::multiplayer_offline_check::hooks_at(reinterpret_cast<std::uintptr_t>(net)));
            // All check_pulse hooks together: tick_wrap, offline_check, rejoin_window and stall_guard.
            hooks.install("stall_guard", rf::multiplayer_stall_guard::hooks_at(reinterpret_cast<std::uintptr_t>(net)));
        }
        const bool fixed = variant != 0;
        for (const auto& c : cases) {
            const auto r = run(vtable, &service, fixed ? rw::peer_timeout_ms : 20000, c.offline_elapsed, c.peer_silence);
            const std::string name = std::string(c.name) + (fixed ? " (fixed)" : " (vanilla)");
            check(r.state == (fixed ? c.fixed_state : c.vanilla_state), name + ": state");
            check(r.self_drop == (fixed ? c.fixed_self : c.vanilla_self), name + ": self drop");
            check(r.peer_drop == (fixed ? c.fixed_peer : c.vanilla_peer), name + ": peer drop");
            if (r.state == 1) {
                const float expected = static_cast<float>(c.offline_elapsed) / (fixed ? 55000.0f : 15000.0f);
                check(std::fabs(r.progress - expected) < 1e-4f, name + ": progress");
            }
            ++passed;
        }
    }

    // apply_to_current uses the native setter on the object get_netsys_object_ptr published.
    alignas(16) byte current[0x400]{};
    field<unsigned>(current, 0x26c) = 20000;
    auto* slot = reinterpret_cast<std::uint32_t*>(net + 0x11edf8);
    check(*slot == 0, "no NetLib object in the test process");
    check(!rw::apply_to_current(reinterpret_cast<std::uintptr_t>(net)), "nothing to apply without object");
    *slot = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(current));
    check(rw::apply_to_current(reinterpret_cast<std::uintptr_t>(net)) && field<unsigned>(current, 0x26c) == 60000,
          "current object timeout");
    *slot = 0;

    hooks.remove("stall_guard");
    hooks.remove("offline_check");
    hooks.remove("tick_wrap");
    hooks.remove("rejoin_window");
    for (const auto& hook : fix)
        check(std::memcmp(net + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "restored " + hook.name);
    hooks.remove("test_record_timeouts");
    check(hooks.count() == 0, "all NetLib hooks removed");
    std::cout << "PASS NetLib: " << passed << " original check_pulse cases (vanilla, fix, fix with tick_wrap, offline_check and stall_guard), setter, rollback\n";
}

void proxy_tests(const std::filesystem::path& path) {
    const auto identity = rf::inspect_binary(path);
    check(rw::supported_proxy(identity), "proxy identity");
    auto* proxy = reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));
    check(proxy != nullptr, "load proxy");
    const auto hooks_requested = rw::proxy_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
    for (const auto& hook : hooks_requested)
        check(std::memcmp(proxy + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "site " + hook.name);
    check(bytes(proxy, 0x1dec3, {0xff, 0x87, 0x9c, 0x02, 0x00, 0x00}), "push increments the cache size first");
    check(bytes(proxy, 0x1dee0, {0x8b, 0x8f, 0x94, 0x02, 0x00, 0x00}), "trim loop start");
    check(bytes(proxy, 0x1df61, {0x8b, 0x8d, 0x78, 0xff, 0xff, 0xff}), "trim exit");
    check(bytes(proxy, 0x1df39, {0x8b, 0x87, 0x9c, 0x02, 0x00, 0x00, 0x83, 0xc0, 0xff}), "loop decrements into EAX");
    rf::HookManager hooks(proxy, identity.image_size);
    hooks.install("rejoin_cache", hooks_requested);
    hooks.remove("rejoin_cache");
    for (const auto& hook : hooks_requested)
        check(std::memcmp(proxy + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "restored " + hook.name);
    std::cout << "PASS proxy: cache sites, branch targets, install and rollback\n";
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 3, "usage: RoNFixesRejoinWindowTests <CrossplayNetLib.dll> <CrossplayProxy.dll>");
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        SetUnhandledExceptionFilter(report_exception);
        net_tests(std::filesystem::canonical(argv[1]));
        proxy_tests(std::filesystem::canonical(argv[2]));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
