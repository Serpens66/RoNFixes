#include "module.hpp"
#include "deadline.hpp"
#include "ready_cancel.hpp"
#include "fixes/multiplayer_ready_slot_guard/module.hpp"
#include <Windows.h>
#include <cstring>
#include "core/platform.hpp"
namespace rf::multiplayer_connection_deadline {
namespace {
std::uintptr_t executable_base{};
void* original_check{};
void* original_predicate{};
using Check = int(__thiscall*)(void*);
#ifdef RONFIXES_TESTING
std::uint64_t (*test_clock)(){};
SessionProvider test_session_provider{};
RecoveryProvider test_recovery_provider{};
#endif
std::uint64_t now() noexcept {
    const auto error = GetLastError();
#ifdef RONFIXES_TESTING
    const auto ticks = test_clock ? test_clock() : GetTickCount64();
#else
    const auto ticks = GetTickCount64();
#endif
    SetLastError(error);
    return ticks;
}
std::optional<multiplayer_start_attempt::Context> snapshot(void* window) noexcept {
#ifdef RONFIXES_TESTING
    if (test_session_provider) return test_session_provider(reinterpret_cast<std::uintptr_t>(window));
#endif
    return multiplayer_start_attempt::connection_context(reinterpret_cast<std::uintptr_t>(window));
}
bool session_valid(void* window) noexcept {
    if (Attempt::retired_for(window)) return false;
    auto live=snapshot(window);
    if (live && Attempt::matches_session(window,live->service,live->lobby)) return true;
    Attempt::retire_window(window);
    return false;
}
int __fastcall check(void* window, void*) {
    // Timer shutdown can dispatch callbacks into this window before recovery ends.
    if (ReadyCancellation::blocks_timer(window)) return 0;
    Attempt attempt(window, now());
    auto live=snapshot(window);
    if (!live) {
        rf::runtime_event("MPCONNECT event=entry_rejected reason=no_current_session");
        return 0;
    }
    try { attempt.bind_session(live->service,std::move(live->lobby)); }
    catch (...) { rf::runtime_event("MPCONNECT event=entry_rejected reason=session_binding_failed");return 0; }
    // Native exceptions propagate; the stack deadline is still retired.
    const int result=reinterpret_cast<Check>(original_check)(window);
    if(attempt.interrupted()) {
        if(!session_valid(window)) {
            rf::runtime_event("MPCONNECT event=recovery_skipped reason=session_retired");
            return 0;
        }
        rf::runtime_event("MPCONNECT event=recovery_begin");
        bool recovered;
#ifdef RONFIXES_TESTING
        if(test_recovery_provider)recovered=test_recovery_provider(window,session_valid);
        else
#endif
        recovered=recover_interrupted(window,session_valid);
        rf::runtime_event(recovered ? "MPCONNECT event=recovery_end result=restored" :
            "MPCONNECT event=recovery_end result=interrupted");
        // A premature modal exit never becomes a successful connection check.
        return 0;
    }
    return result;
}
int __fastcall predicate(void* payload, void*) {
    // This hook receives the lambda payload; unlike the delayed writer's
    // std::function wrapper, its captured window is at offset zero.
    void* window{};
    std::memcpy(&window, payload, sizeof(window));
    if (!session_valid(window)) return 0;
    if (Attempt::poll(window, now()) == Poll::expired) {
        auto status = static_cast<unsigned char*>(window) + 0x1f2c;
        int value{};
        std::memcpy(&value, status, sizeof(value));
        if (value == 1) {
            value = 2;
            std::memcpy(status, &value, sizeof(value));
        }
    }
    return reinterpret_cast<Check>(original_predicate)(payload);
}
void modal_return(safetyhook::Context& context) {
    auto window=reinterpret_cast<void*>(context.ebx);
    if (session_valid(window)) {
        if(context.eax!=0)return; // Predicate finished: native success/timeout path.
        Attempt::interrupt_current(window);
    }
    // At this exact boundary the modal argument is destroyed and EH state is
    // -1; the telemetry vector has not been constructed. Return through the
    // original epilogue without touching a retired window or sending requests.
    // A live premature modal exit also returns false; its owner retains the
    // interruption marker for subsequent scoped recovery outside this frame.
    context.esi=0;
    context.eip=static_cast<std::uint32_t>(executable_base+0x1bd005);
}
void __fastcall retired_timeout(void*, void*) noexcept {
    // Never read this delayed callback's captured window. It may already be
    // destroyed; timeout ownership belongs to the synchronous modal scope.
}
}
void connect_session_tracking() {
    multiplayer_start_attempt::set_session_observers({
        Attempt::retire_service,Attempt::retire_lobby,
        [](std::uintptr_t window) noexcept {Attempt::retire_window(reinterpret_cast<void*>(window));}
    });
}
std::vector<HookRequest> hooks(std::uintptr_t executable) {
    if (!executable) throw std::logic_error("Missing connection executable base");
    executable_base=executable;
    std::vector<HookRequest> requests{
        {"connection_deadline_scope",0x1bc9b0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(check),&original_check},
        {"connection_deadline_poll",0x61980,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(predicate),&original_predicate},
        {"connection_deadline_retire_writer",0x67a30,{0x8b,0x41,0x04,0x85,0xc0},HookKind::inline_hook,reinterpret_cast<void*>(retired_timeout)},
        {"connection_deadline_modal_return",0x1bcb2b,{0xc7,0x45,0xe4,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(modal_return)}
    };
    // Install recovery and its local-slot precondition in the same transaction.
    auto recovery=ready_cancel_hooks(executable);
    requests.insert(requests.end(),recovery.begin(),recovery.end());
    auto slot=multiplayer_ready_slot_guard::hooks(executable);
    requests.insert(requests.end(),slot.begin(),slot.end());
    return requests;
}
#ifdef RONFIXES_TESTING
void set_test_recovery_provider(RecoveryProvider provider) noexcept {test_recovery_provider=provider;}
void set_test_session_provider(SessionProvider provider) noexcept {test_session_provider=provider;}
void set_test_clock(std::uint64_t (*clock)()) noexcept { test_clock=clock; }
#endif
}
