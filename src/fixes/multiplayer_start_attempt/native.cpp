#include "native.hpp"
#include "thread_bound.hpp"
#include "native_strings.hpp"
#include "identity.hpp"
#include "core/health.hpp"
#include <intrin.h>
#include <cstring>
#include <algorithm>

namespace rf::multiplayer_start_attempt {
namespace {
std::uintptr_t game_base{}, proxy_base{};
ThreadBound* state{};
SessionObservers session_observers{};
std::atomic<bool> tracking_healthy{true};
std::atomic<bool> callbacks_seen{false};
std::atomic<unsigned long long> trace_sequence{0};
void* originals[7]{};
using Copy = void*(__thiscall*)(void*, void*);
using One = void(__thiscall*)(void*, void*);
using Two = void(__thiscall*)(void*, void*, void*);
using Delete = void(__thiscall*)(void*, unsigned);
struct Environment {
    alignas(16) unsigned char floating[512];
    DWORD error = GetLastError();
    Environment() { _fxsave(floating); }
    ~Environment() { SetLastError(error); _fxrstor(floating); }
};
void failed(const char* operation) noexcept {
    rf::latch_runtime_failure(tracking_healthy, "start_callbacks", operation);
}
void trace(const char* event, std::uintptr_t object, std::uintptr_t related, const char* detail,
           std::uint32_t result = 0, bool result_known = false) noexcept {
    char message[384]{};
    std::snprintf(message, sizeof(message),
        "MPSTART seq=%llu tick_ms=%llu tid=%lu event=%s object=0x%08x related=0x%08x detail=%s result_known=%u result=0x%08x",
        ++trace_sequence, GetTickCount64(), GetCurrentThreadId(), event,
        static_cast<unsigned>(object), static_cast<unsigned>(related), detail,
        static_cast<unsigned>(result_known), result);
    rf::runtime_event(message);
}
const char* label(Delivery result) noexcept {
    switch(result) {
    case Delivery::unknown: return "unknown";
    case Delivery::stale: return "stale";
    case Delivery::duplicate: return "duplicate";
    case Delivery::accepted: return "accepted";
    }
    return "invalid";
}
template<class Function>
bool bookkeeping(const char* operation, Function&& function) noexcept {
    Environment environment;
    callbacks_seen.store(true);
    if (!tracking_healthy.load()) return false;
    try {
        if (!state || !state->healthy()) { failed(operation); return false; }
        const bool result = function();
        if (!state->healthy()) failed(operation);
        return result;
    } catch (...) { failed(operation); return false; }
}
bool read(std::uint32_t address, void* out, std::size_t size) noexcept {
    SIZE_T count{};
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), out, size, &count)
        && count == size;
}
std::uintptr_t word(std::uintptr_t address) {
    std::uintptr_t value{};
    if (!read(address, &value, sizeof(value))) throw std::runtime_error("Unreadable start state");
    return value;
}
std::wstring wide(std::uintptr_t address) {
    // Budget only: never silently truncate an identity.
    auto value = read_native_string<wchar_t>(address, read, 65536);
    if (!value) throw std::runtime_error("Unreadable start lobby ID");
    return std::move(*value);
}
Context current(std::uintptr_t service) {
    Context result{service, word(game_base + 0x8ab3a0), {}};
    if (!result.window) return result;
    if (!service || service > UINT32_MAX - 0x734 || word(service) != proxy_base + 0x9adc4)
        throw std::runtime_error("Unexpected start service");
    if (!word(service + 0x734)) return result; // No live game-lobby handle.
    auto bytes = read_native_string<char>(service + 0x484, read, 65536);
    if (!bytes) throw std::runtime_error("Unreadable current lobby ID");
    auto value = decode_lobby_id(*bytes);
    if (!value) throw std::runtime_error("Unsupported current lobby encoding");
    result.lobby = std::move(*value);
    return result;
}
template<Kind kind, unsigned Vtable>
void root(safetyhook::Context& context) {
    bookkeeping(__func__, [&] {
        if (word(context.esi) != proxy_base + Vtable) throw std::runtime_error("Unexpected root callback");
        const auto service = word(context.esi + 8);
        const auto requested = wide(context.esi + 0xc);
        auto live = current(service);
        // Preserve Vanilla's synchronous error path for an invalid request.
        // Registering it with the wrong ID would suppress its own UI error callback.
        if (!live.window || live.lobby.empty() || live.lobby != requested) {
            trace(kind == Kind::start ? "root_start" : "root_cancel", context.esi, service, "passthrough_invalid_context");
            return state->leave_or_stop(service);
        }
        const bool registered = state->start(context.esi, std::move(live), kind);
        trace(kind == Kind::start ? "root_start" : "root_cancel", context.esi, service, registered ? "tracked" : "failed");
        return registered;
    });
}
void inherit(std::uintptr_t source, std::uintptr_t destination) {
    auto status = state->status(source);
    if (!status) { failed(__func__); return; }
    if (*status == Delivery::unknown) return;
    if (!state->copy(source, destination).value_or(false)) failed(__func__);
    else trace("copy", destination, source, "linked");
}
void outer_created(safetyhook::Context& context) {
    bookkeeping(__func__, [&] {
        if (word(context.esi) != proxy_base + 0x9c6e4) throw std::runtime_error("Unexpected lock callback");
        inherit(word(context.esi + 0x34), context.esi);
        return true;
    });
}
template<unsigned Index>
void* __fastcall copied(void* self, void*, void* storage) {
    // A native allocation/copy exception must not publish a partial destination.
    auto result = reinterpret_cast<Copy>(originals[Index])(self, storage);
    bookkeeping(__func__, [&] { inherit(reinterpret_cast<std::uintptr_t>(self), reinterpret_cast<std::uintptr_t>(result)); return true; });
    return result;
}
bool suppress(void* self, bool outer, void* result_pointer) noexcept {
    return bookkeeping(__func__, [&] {
        const auto address = reinterpret_cast<std::uintptr_t>(self);
        auto status = state->status(address);
        if (!status) return false;
        std::uint32_t native_result{};
        const bool known = read(reinterpret_cast<std::uintptr_t>(result_pointer), &native_result, sizeof(native_result));
        const char* event = outer ? "outer_dispatch" : "inner_result";
        if (*status == Delivery::unknown) { trace(event,address,0,"unknown",native_result,known); return false; }
        // Do this before dereferencing a possibly destroyed captured service.
        if (*status == Delivery::stale || *status == Delivery::duplicate) { trace(event,address,0,label(*status),native_result,known); return true; }
        auto service = word(address + 8);
        if (outer) {
            if (service < 0x2c8) throw std::runtime_error("Invalid captured multiplayer object");
            service -= 0x2c8;
        }
        auto live = current(service);
        auto result = outer ? state->inspect(address, live) : state->claim(address, live);
        trace(event,address,service,result ? label(*result) : "unavailable",native_result,known);
        return result && (*result == Delivery::stale || *result == Delivery::duplicate);
    });
}
void __fastcall invoked_inner(void* self, void*, void* result) {
    if (!suppress(self, false, result)) reinterpret_cast<One>(originals[3])(self, result);
}
void __fastcall invoked_outer(void* self, void*, void* change, void* status) {
    if (!suppress(self, true, status)) reinterpret_cast<Two>(originals[4])(self, change, status);
}
template<unsigned Index>
void __fastcall disposed(void* self, void*, unsigned deallocate) {
    bookkeeping(__func__, [&] {
        const auto address = reinterpret_cast<std::uintptr_t>(self);
        const auto vtable = word(address);
        const bool ours = Index == 5 ? (vtable == proxy_base + 0x9ad54 || vtable == proxy_base + 0x9ada8)
                                     : vtable == proxy_base + 0x9c6e4;
        if (ours) trace("destroy",address,0,Index == 5 ? "inner" : "outer");
        return !ours || state->destroy(address);
    });
    reinterpret_cast<Delete>(originals[Index])(self, deallocate);
}
void manager_leave(safetyhook::Context& c) { bookkeeping(__func__, [&] {
    if (session_observers.service) session_observers.service(c.eax);
    trace("manager_leave",c.eax,0,"retire"); return state->leave_or_stop(c.eax);
}); }
void stop(safetyhook::Context& c) { bookkeeping(__func__, [&] {
    if (session_observers.service) session_observers.service(c.ecx);
    trace("session_stop",c.ecx,0,"retire"); return state->leave_or_stop(c.ecx);
}); }
void destroying(safetyhook::Context& c) { bookkeeping(__func__, [&] {
    if (session_observers.service) session_observers.service(c.edi);
    trace("service_destroy",c.edi,0,"retire"); return state->leave_or_stop(c.edi);
}); }
void service_leave(safetyhook::Context& c) {
    bookkeeping(__func__, [&] {
        const auto lobby = wide(word(c.esp + 4));
        if (session_observers.lobby) session_observers.lobby(c.ecx,lobby);
        trace("service_leave",c.ecx,0,"requested"); return state->leave_lobby(c.ecx,lobby);
    });
}
void close_window(safetyhook::Context& c) { bookkeeping(__func__, [&] {
    if (session_observers.window) session_observers.window(c.ecx);
    trace("window_close",c.ecx,0,"retire"); return state->close_window(c.ecx);
}); }
void modal_return(safetyhook::Context& c) { bookkeeping(__func__, [&] {
    if (session_observers.window) session_observers.window(c.esi);
    trace("modal_return",c.esi,0,"retire"); return state->close_window(c.esi);
}); }
}
bool healthy() noexcept { return tracking_healthy.load() && state && state->healthy(); }
std::optional<Context> connection_context(std::uintptr_t window) noexcept {
    Environment environment;
    if (!window || !healthy()) return std::nullopt;
    try {
        // Service() returns this static object, but calling it can construct a
        // new service during teardown. Read only the existing audited object.
        auto context=current(proxy_base+0xc3a88);
        if (context.window!=window || context.lobby.empty()) return std::nullopt;
        return context;
    } catch (...) {
        failed(__func__);
        return std::nullopt;
    }
}
void set_session_observers(SessionObservers observers) {
    if (callbacks_seen.load()) throw std::logic_error("Session observers cannot change after callbacks begin");
    session_observers=observers;
}
void prepare(std::uintptr_t executable, std::uintptr_t proxy) {
    if (!executable || !proxy) throw std::logic_error("Invalid start adapter preparation");
    if (state) {
        // Initialization may retry after HookManager has rolled back both modules.
        // Never rebind a live registry or reuse still-published trampolines.
        if (executable == game_base && proxy == proxy_base && healthy() && !callbacks_seen.load()
            && std::all_of(std::begin(originals), std::end(originals), [](void* p) { return !p; })) return;
        throw std::logic_error("Start adapter preparation is already in use");
    }
    auto next = new ThreadBound;
    game_base = executable; proxy_base = proxy; state = next;
    // Installed callbacks may survive CRT shutdown; deliberate process lifetime.
}
std::vector<HookRequest> game_hooks() {
    std::vector<HookRequest> requests{
        {"start_manager_leave",0x64078a,{0x8b,0x10,0xff,0x92,0xcc,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(manager_leave)},
        {"start_window_close",0x1c6710,{0x56,0x8b,0xf1,0x8b,0x86,0x74,0x22,0,0},HookKind::mid_hook,reinterpret_cast<void*>(close_window)},
        {"start_modal_return",0x1c7e44,{0xc7,0x05,0xa0,0xb3,0xca,0,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(modal_return)}
    };
    // The modal-clear instruction embeds an absolute address relocated by Windows.
    // Keep the audited RVA, but compare against the actual module's operand.
    if (!game_base) throw std::logic_error("Start adapter not prepared");
    const auto current_pointer = game_base + 0x8ab3a0;
    std::memcpy(requests[2].expected.data()+2, &current_pointer, sizeof(current_pointer));
    return requests;
}
std::vector<HookRequest> proxy_hooks() {
    return {
        {"start_capture",0x18a1e,{0x89,0xb5,0x74,0xff,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(root<Kind::start,0x9ad54>)},
        {"cancel_capture",0x18ec9,{0x89,0xb5,0x74,0xff,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(root<Kind::cancel,0x9ada8>)},
        {"start_outer_capture",0x35dac,{0x89,0xb5,0x38,0xfe,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(outer_created)},
        {"start_copy",0x24c30,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copied<0>),&originals[0]},
        {"cancel_copy",0x24b60,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copied<1>),&originals[1]},
        {"start_outer_copy",0x384e0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copied<2>),&originals[2]},
        {"start_invoke",0x24b40,{0x55,0x8b,0xec,0x8b,0x45,0x08},HookKind::inline_hook,reinterpret_cast<void*>(invoked_inner),&originals[3]},
        {"start_outer_invoke",0x38470,{0x55,0x8b,0xec,0x83,0xec,0x08},HookKind::inline_hook,reinterpret_cast<void*>(invoked_outer),&originals[4]},
        {"start_delete",0x24530,{0x55,0x8b,0xec,0x56,0x8b,0xf1},HookKind::inline_hook,reinterpret_cast<void*>(disposed<5>),&originals[5]},
        {"start_outer_delete",0x26130,{0x55,0x8b,0xec,0x56,0x8b,0xf1},HookKind::inline_hook,reinterpret_cast<void*>(disposed<6>),&originals[6]},
        {"start_service_leave",0x17fe0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(service_leave)},
        {"start_service_stop",0x14d60,{0x55,0x8b,0xec,0x83,0xe4,0xf0},HookKind::mid_hook,reinterpret_cast<void*>(stop)},
        {"start_service_destroy",0x141dd,{0x8d,0x8f,0xa8,0x09,0,0},HookKind::mid_hook,reinterpret_cast<void*>(destroying)}
    };
}
}
