// Game-backed test for multiplayer_offline_check. Loads the supported EE 2024 CrossplayNetLib.dll
// and runs the original CrossplayNetLibSys::check_pulse (RVA 0x1a2e0) on a synthetic system object.
// The clock (GetTickCount64) and InternetGetConnectedState imports are redirected to test stubs.
// A test-only hook at 0x1a62c records the native timeout list and skips its teardown path, so no
// player is destroyed and no network or game code beyond check_pulse runs.
#include "fixes/multiplayer_offline_check/module.hpp"
#include "fixes/multiplayer_tick_wrap/module.hpp"
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using byte = unsigned char;
byte* base;
std::uint32_t clock_value;
BOOL wininet_result;
unsigned wininet_calls;
int session_status = 2;
int timed_out_count = -1;
bool local_timed_out;

void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }
LONG WINAPI report_exception(EXCEPTION_POINTERS* p) {
    const auto address = reinterpret_cast<std::uintptr_t>(p->ExceptionRecord->ExceptionAddress);
    std::cerr << "EXCEPTION code=" << std::hex << p->ExceptionRecord->ExceptionCode << " rva=" << (address - reinterpret_cast<std::uintptr_t>(base)) << std::dec << '\n';
    return EXCEPTION_EXECUTE_HANDLER;
}
template<class T> T& field(void* p, unsigned offset) { return *reinterpret_cast<T*>(static_cast<byte*>(p) + offset); }

ULONGLONG __stdcall clock_now() { return clock_value; }
BOOL __stdcall connected_state(LPDWORD flags, DWORD) { ++wininet_calls; if (flags) *flags = 0; return wininet_result; }
int __fastcall status(void*, void*) { return session_status; }
int __fastcall allow_timeout(void*, void*) { return 0x40; }
void __fastcall log_line(void*, void*, void*) {}

void record_timeouts(safetyhook::Context& context) {
    // At 0x1a62c EDI holds the number of timed-out players; [EBP-0x68] is the index array.
    timed_out_count = static_cast<int>(context.edi);
    local_timed_out = false;
    const auto* indices = *reinterpret_cast<std::uint32_t* const*>(context.ebp - 0x68);
    for (int i = 0; i < timed_out_count; ++i) local_timed_out |= indices[i] == 0;
    context.eip = reinterpret_cast<std::uintptr_t>(base) + 0x1a854; // native path for an empty list
}

void redirect_import(unsigned rva, void* target) {
    DWORD old{};
    check(VirtualProtect(base + rva, 4, PAGE_READWRITE, &old) != 0, "unprotect import");
    field<void*>(base, rva) = target;
    check(VirtualProtect(base + rva, 4, old, &old) != 0, "protect import");
}

struct Case {
    const char* name;
    BOOL wininet;
    std::uint32_t now, start, last_query, remote_pulse;
    bool second_remote_alive;
    int status;
    // Expected outcomes: vanilla and fixed.
    bool vanilla_cleared, fixed_cleared;
    int vanilla_state, fixed_state;
    bool vanilla_self_drop, fixed_self_drop;
};

struct Result { bool cleared; int state; bool self_drop; unsigned queries; };

Result run(const Case& test, void** vtable, void* service, void* const* player_vtable) {
    alignas(16) byte sys[0x400]{};
    alignas(16) byte players[3][0xac]{};
    field<void**>(sys, 0) = vtable;
    field<unsigned>(sys, 4) = test.second_remote_alive ? 3u : 2u;
    for (unsigned i = 0; i < 3; ++i) {
        field<void* const*>(players[i], 0) = player_vtable;
        field<unsigned>(players[i], 0x20) = i == 0 ? 4u : 0u;     // slot 0 is the local player
        field<void*>(sys, 8 + 4 * i) = players[i];
    }
    field<unsigned>(players[0], 0xa0) = test.now;                   // loopback keeps the own pulse fresh
    field<unsigned>(players[1], 0xa0) = test.remote_pulse;
    field<unsigned>(players[2], 0xa0) = test.now - 100;             // optional second remote player
    field<void*>(sys, 0x28) = players[0];
    field<unsigned>(sys, 0x58) = 0x40;
    field<void*>(sys, 0xcc) = service;
    field<unsigned>(sys, 0x26c) = 20000;
    field<unsigned>(sys, 0x2dc) = test.now;                         // no pulse send in this call
    field<byte>(sys, 0x340) = 1;                                    // offline check active
    field<unsigned>(sys, 0x344) = test.start;
    field<unsigned>(sys, 0x34c) = test.last_query;
    field<byte>(sys, 0x354) = 1;
    clock_value = test.now;
    wininet_result = test.wininet;
    wininet_calls = 0;
    session_status = test.status;
    timed_out_count = -1;
    local_timed_out = false;
    reinterpret_cast<void(__thiscall*)(void*)>(base + 0x1a2e0)(sys);
    check(timed_out_count >= 0, std::string(test.name) + ": native list not reached");
    return {field<byte>(sys, 0x340) == 0, field<int>(sys, 0x30), local_timed_out, wininet_calls};
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 2, "usage: RoNFixesOfflineCheckTests <CrossplayNetLib.dll>");
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        SetUnhandledExceptionFilter(report_exception);
        const auto path = std::filesystem::canonical(argv[1]);
        const auto identity = rf::inspect_binary(path);
        check(rf::multiplayer_offline_check::supported(identity), "unsupported NetLib identity");
        auto wrong = identity; wrong.age = 2;
        check(!rf::multiplayer_offline_check::supported(wrong), "age mismatch accepted");
        base = reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));
        check(base != nullptr, "load NetLib");
        redirect_import(0x6f050, reinterpret_cast<void*>(clock_now));
        redirect_import(0x6f198, reinterpret_cast<void*>(connected_state));

        // Copy of the native CrossplayNetLibSys vtable; a non-native table makes check_pulse use
        // the virtual allow_timeout and log slots, which the test supplies.
        static void* vtable[0x100];
        std::memcpy(vtable, base + 0x7637c, sizeof vtable);
        vtable[0x4c / 4] = reinterpret_cast<void*>(allow_timeout);
        vtable[0xb4 / 4] = reinterpret_cast<void*>(log_line);
        static void* service_table[8]{};
        service_table[7] = reinterpret_cast<void*>(status);
        static void* service = service_table; // object whose first field is its vtable
        auto* const* player_vtable = reinterpret_cast<void* const*>(base + 0x77c98);

        rf::HookManager hooks(base, identity.image_size);
        hooks.install("test_record_timeouts", std::vector<rf::HookRequest>{
            {"record_timeouts", 0x1a62c, {0x33, 0xdb, 0x85, 0xff, 0x0f, 0x8e, 0x1e, 0x02, 0x00, 0x00},
             rf::HookKind::mid_hook, reinterpret_cast<void*>(record_timeouts)}});
        const auto fix = rf::multiplayer_offline_check::hooks_at(reinterpret_cast<std::uintptr_t>(base));
        const auto wrap = rf::multiplayer_tick_wrap::hooks_at(reinterpret_cast<std::uintptr_t>(base));
        for (const auto& hook : fix)
            check(std::memcmp(base + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "original site bytes");

        constexpr std::uint32_t now = 100000;
        constexpr std::uint32_t wrapped_now = 3000;            // GetTickCount64 low part after rollover
        const Case cases[]{
            {"wininet online", TRUE, now, now - 6000, 0, now - 7000, false, 2, true, true, 0, 0, false, false},
            {"offline report, remote pulse after start", FALSE, now, now - 6000, 0, now - 2000, false, 2, false, true, 1, 0, false, false},
            {"offline report, remote pulse before start", FALSE, now, now - 6000, 0, now - 7000, false, 2, false, false, 1, 1, false, false},
            {"offline report, future grace pulse", FALSE, now, now - 6000, 0, now + 20000, false, 2, false, false, 1, 1, false, false},
            {"query shortly before 15 s, remote pulse after start", FALSE, now, now - 14000, 0, now - 3000, false, 2, false, true, 1, 0, false, false},
            // Native boundary kept on purpose: the 15 s check runs after the success branch and the
            // start tick is not reset, so even a WinINet success first seen after 15 s still drops.
            {"first query after 15 s, remote pulse after start", FALSE, now, now - 16000, 0, now - 3000, false, 2, false, true, 2, 2, true, true},
            {"after 15 s, no remote pulse (real disconnect)", FALSE, now, now - 16000, 0, now - 17000, false, 2, false, false, 2, 2, true, true},
            {"silent peer, second remote alive", FALSE, now, now - 6000, 0, now - 7000, true, 2, false, true, 1, 0, false, false},
            // Without a query the native state stays as it was (CONNECTED here, last result success).
            {"query interval not reached", FALSE, now, now - 6000, now - 1000, now - 2000, false, 2, false, false, 0, 0, false, false},
            {"session not started", FALSE, now, now - 6000, 0, now - 2000, false, 1, false, false, 0, 0, false, false},
            {"tick rollover", FALSE, wrapped_now, 0xffffffffu - 2999, 0, 500, false, 2, false, true, 1, 0, false, false},
        };

        unsigned passed = 0;
        for (int variant = 0; variant < 3; ++variant) {
            // 0: vanilla, 1: offline_check, 2: offline_check together with tick_wrap.
            if (variant == 1) {
                bool failed = false;
                try { hooks.install_test_failure("offline_check", fix, 0); } catch (const std::exception&) { failed = true; }
                check(failed && std::memcmp(base + 0x1a3cc, fix[0].expected.data(), 6) == 0, "failed install rolled back");
                hooks.install("offline_check", fix);
            }
            if (variant == 2) hooks.install("tick_wrap", wrap);
            for (const auto& test : cases) {
                const auto result = run(test, vtable, &service, player_vtable);
                const bool fixed = variant != 0;
                // check_pulse uses 5000 ms as the distance when no query happened yet (0x1a383-0x1a38a).
                const bool expect_query = test.status == 2 && (test.last_query == 0 || test.now - test.last_query >= 5000);
                check(result.queries == (expect_query ? 1u : 0u), std::string(test.name) + ": WinINet query count");
                check(result.cleared == (fixed ? test.fixed_cleared : test.vanilla_cleared), std::string(test.name) + ": cleared");
                check(result.state == (fixed ? test.fixed_state : test.vanilla_state), std::string(test.name) + ": state");
                check(result.self_drop == (fixed ? test.fixed_self_drop : test.vanilla_self_drop), std::string(test.name) + ": self drop");
                ++passed;
            }
        }
        hooks.remove("tick_wrap");
        hooks.remove("offline_check");
        for (const auto& hook : fix)
            check(std::memcmp(base + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "restored site bytes");
        hooks.remove("test_record_timeouts");
        check(hooks.count() == 0, "all hooks removed");
        std::cout << "PASS " << passed << " original check_pulse cases (vanilla, offline_check, with tick_wrap); no game/network\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
