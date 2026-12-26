#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <cstring>

// Opening the multiplayer menu without a login waits in TopMenuSelection::validate_online_status. The
// error callback of that login keeps a pointer to a text on the waiting function's stack. Steam can run
// the callback again after the wait ended, which writes through the dead pointer.
// The callback now carries a ticket. The text is written only while the wait that issued it still runs.
// Steam's ticket handler has a second fault: it runs the stored callbacks for every answer, also for one that
// nobody requested. While logged in, that starts a new login and the game closes its lobby browser.
// Such an answer is now ignored unless there is no login at all.
// The causes, the ticket approach and the rule for unrequested answers come from IRoN / RoN-Fix (loginfix.c, commit b12f111), MIT License,
// Copyright (c) 2026 Soul (soul-builds). See ../single_collector/IRoN-LICENSE.md.
namespace rf::multiplayer_login_wait {
namespace {
using Wait = void (__fastcall*)(void*, void*);
using Login = void (__fastcall*)(void*, void*, void*, unsigned char*);
using Report = void (__fastcall*)(void**, void*, void*);
using Answer = void (__fastcall*)(unsigned char*, void*, const int*);
Wait original_wait{};
Login original_login{};
Report original_report{};
Answer original_answer{};
std::uintptr_t image_base;
multiplayer_event_log::Budget login_log{8};
multiplayer_event_log::Budget answer_log{8};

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

// Crossplay::Service()->GetSessionStatus(): 0 stopped, 1 starting, 2 started, 3 stopping.
int session_status() {
    void* const service = (*reinterpret_cast<void* (__cdecl**)()>(image_base + 0x6c503c))();
    if (!service) return 0;
    return (*reinterpret_cast<int (__fastcall***)(void*, void*)>(service))[0x1c / 4](service, nullptr);
}

void __fastcall answer(unsigned char* authentication, void* edx, const int* message) {
    // +0x3c is set by the request and cleared by its answer.
    if (!authentication[0x3c] && session_status() != 0) {
        multiplayer_event_log::write(answer_log, "multiplayer_login_wait", "ignored a Steam ticket answer that was not requested");
        return;
    }
    original_answer(authentication, edx, message);
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Ignore late login errors and unrequested Steam login tickets"}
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
    answer_log.reset();
    constexpr auto kind = HookKind::inline_hook;
    return {
        {"login_wait", 0x19e2f0, {0x55, 0x8b, 0xec, 0x6a, 0xff}, kind, reinterpret_cast<void*>(wait), reinterpret_cast<void**>(&original_wait)},
        {"login_start", 0x19e860, {0x55, 0x8b, 0xec, 0x6a, 0xff}, kind, reinterpret_cast<void*>(login), reinterpret_cast<void**>(&original_login)},
        {"login_error", 0x05b110, {0x55, 0x8b, 0xec, 0x8b, 0x55, 0x08, 0x83, 0xc1, 0x04}, kind, reinterpret_cast<void*>(report),
         reinterpret_cast<void**>(&original_report)},
        {"login_ticket_answer", 0x62c120, {0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xc6, 0x41, 0x3c, 0x00}, kind, reinterpret_cast<void*>(answer),
         reinterpret_cast<void**>(&original_answer)},
    };
}
}
