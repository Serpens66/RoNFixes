#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <cstring>

// Opening the multiplayer menu without a login waits in TopMenuSelection::validate_online_status. The
// error callback of that login keeps a pointer to a text on the waiting function's stack. Steam can run
// the callback again after the wait ended, which writes through the dead pointer.
// The callback now carries a ticket. The text is written only while the wait that issued it still runs.
// The cause and the ticket approach come from IRoN / RoN-Fix (loginfix.c, commit b12f111), MIT License,
// Copyright (c) 2026 Soul (soul-builds). See ../single_collector/IRoN-LICENSE.md.
namespace rf::multiplayer_login_wait {
namespace {
using Wait = void (__fastcall*)(void*, void*);
using Login = void (__fastcall*)(void*, void*, void*, unsigned char*);
using Report = void (__fastcall*)(void**, void*, void*);
Wait original_wait{};
Login original_login{};
Report original_report{};
std::uintptr_t image_base;
multiplayer_event_log::Budget login_log{8};

// Menu thread only: Steam callbacks are pumped there as well.
struct Active { void* text{}; std::uintptr_t ticket{}; };
Active active;
unsigned waits{};
std::uintptr_t last_ticket{};

struct Scope {
    Active previous = active;
    Scope() { active = {}; ++waits; }
    ~Scope() { active = previous; --waits; }
};

void __fastcall wait(void* menu, void* edx) {
    Scope scope;
    original_wait(menu, edx);
}

void __fastcall login(void* self, void* edx, void* success, unsigned char* error) {
    // std::function keeps the address of its callable at +0x24; the callable captures the text pointer.
    auto** callable = *reinterpret_cast<void***>(error + 0x24);
    if (waits && callable && callable[0] == reinterpret_cast<void*>(image_base + 0x73ed00)) {
        last_ticket = (last_ticket + 2) | 1;   // odd, so it never equals an aligned text address
        active = {callable[1], last_ticket};
        callable[1] = reinterpret_cast<void*>(last_ticket);
    }
    original_login(self, edx, success, error);
}

void __fastcall report(void** callable, void* edx, void* message) {
    if (active.text && reinterpret_cast<std::uintptr_t>(callable[1]) == active.ticket) {
        void* bound[2]{callable[0], active.text};
        original_report(bound, edx, message);
        return;
    }
    multiplayer_event_log::write(login_log, "multiplayer_login_wait", "dropped a login error that arrived after the wait ended");
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Ignore login errors that arrive after the wait ended"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    active = {};
    waits = 0;
    login_log.reset();
    constexpr auto kind = HookKind::inline_hook;
    return {
        {"login_wait", 0x19e2f0, {0x55, 0x8b, 0xec, 0x6a, 0xff}, kind, reinterpret_cast<void*>(wait), reinterpret_cast<void**>(&original_wait)},
        {"login_start", 0x19e860, {0x55, 0x8b, 0xec, 0x6a, 0xff}, kind, reinterpret_cast<void*>(login), reinterpret_cast<void**>(&original_login)},
        {"login_error", 0x05b110, {0x55, 0x8b, 0xec, 0x8b, 0x55, 0x08, 0x83, 0xc1, 0x04}, kind, reinterpret_cast<void*>(report),
         reinterpret_cast<void**>(&original_report)},
    };
}
}
