#include "core/health.hpp"
#include "module.hpp"
#include "fixes/multiplayer_creation_attempt/client_pin.hpp"
#include <windows.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>
namespace rf::multiplayer_close_guard {
namespace {
using multiplayer_creation_attempt::ClientPin;
struct Ticket {
    std::uintptr_t service;
    ClientPin client;
    std::atomic<bool> retired{false},entered{false};
    Ticket(std::uintptr_t s,std::uintptr_t vt):service(s),client(GetCurrentThreadId(),vt) {}
    bool current() const noexcept {
        return !retired.load() && client.matches(reinterpret_cast<const std::uintptr_t*>(service+0x208));
    }
};
std::uintptr_t module_base;
struct CallbackState {
    std::mutex mutex;
    std::unordered_map<std::uintptr_t,std::shared_ptr<Ticket>> copies;
};
CallbackState& callback_state() {
    // Native weak-control releases are unsafe during CRT/DLL teardown. Normal
    // callback disposal still erases tickets; only outstanding tickets survive exit.
    static auto* state=new CallbackState;
    return *state;
}
std::atomic<bool> tracking_healthy{true};
Retirement retirement_observer{};
ConnectionObservers connection_observers{};
void* originals[4]{};
struct Invocation;
thread_local Invocation* active;
struct Invocation {
    std::shared_ptr<Ticket> ticket;
    Invocation* previous;
    explicit Invocation(std::shared_ptr<Ticket> t):ticket(std::move(t)),previous(active){active=this;}
    ~Invocation(){active=previous;}
};
std::shared_ptr<Ticket> find(void* p) {
    std::lock_guard lock(callback_state().mutex);
    auto it=callback_state().copies.find(reinterpret_cast<std::uintptr_t>(p));
    return it==callback_state().copies.end()?nullptr:it->second;
}
void constructed(safetyhook::Context& ctx) {
    try {
        auto object=reinterpret_cast<const std::uintptr_t*>(ctx.ebp-0x38);
        if(object[0]!=module_base+0x9b428 || object[1]!=ctx.esi){rf::latch_runtime_failure(tracking_healthy,"close_callbacks",__func__);return;}
        auto ticket=std::make_shared<Ticket>(object[1],module_base+0x9c0fc);
        if(!ticket->client.bind(reinterpret_cast<const std::uintptr_t*>(object[1]+0x208))) {
            rf::latch_runtime_failure(tracking_healthy,"close_callbacks",__func__);return;
        }
        std::lock_guard lock(callback_state().mutex);
        callback_state().copies[reinterpret_cast<std::uintptr_t>(object)]=std::move(ticket);
    }catch(...){rf::latch_runtime_failure(tracking_healthy,"close_callbacks",__func__);}
}
void* __fastcall copy(void* self,void*,void* storage) {
    auto result=reinterpret_cast<void*(__thiscall*)(void*,void*)>(originals[0])(self,storage);
    try {
        auto ticket=find(self);
        if(ticket){std::lock_guard lock(callback_state().mutex);callback_state().copies[reinterpret_cast<std::uintptr_t>(result)]=std::move(ticket);}
    }catch(...){rf::latch_runtime_failure(tracking_healthy,"close_callbacks",__func__);}
    return result;
}
void __fastcall invoke(void* self,void*,void* success,void* description) {
    std::shared_ptr<Ticket> ticket;
    try {ticket=find(self);}catch(...){rf::latch_runtime_failure(tracking_healthy,"close_callbacks",__func__);}
    // Unknown callbacks preserve the original path; known obsolete copies never do.
    if(ticket && (!ticket->current() || ticket->entered.exchange(true)))return;
    Invocation scope(std::move(ticket));
    reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(originals[1])(self,success,description);
}
void checkpoint(safetyhook::Context& ctx) {
    if(active && active->ticket && !active->ticket->current())ctx.eip=module_base+0x238c0;
}
void __fastcall dispose(void* self,void*,unsigned deallocate) {
    if(connection_observers.disposing)connection_observers.disposing(reinterpret_cast<std::uintptr_t>(self));
    if(*static_cast<const std::uintptr_t*>(self)==module_base+0x9b428) {
        try {std::lock_guard lock(callback_state().mutex);callback_state().copies.erase(reinterpret_cast<std::uintptr_t>(self));}
        catch(...){rf::latch_runtime_failure(tracking_healthy,"close_callbacks",__func__);}
    }
    reinterpret_cast<void(__thiscall*)(void*,unsigned)>(originals[2])(self,deallocate);
}
void retire(void* slot) noexcept {
    try {
        std::lock_guard lock(callback_state().mutex);
        for(auto& [address,ticket]:callback_state().copies)
            if(ticket->service+0x208==reinterpret_cast<std::uintptr_t>(slot))ticket->retired=true;
        // A running callback may have lost its last registered copy through reentrancy.
        for(auto frame=active;frame;frame=frame->previous)
            if(frame->ticket && frame->ticket->service+0x208==reinterpret_cast<std::uintptr_t>(slot))frame->ticket->retired=true;
    }catch(...){rf::latch_runtime_failure(tracking_healthy,"close_callbacks",__func__);}
}
void stopping(safetyhook::Context& ctx) {
    retire(reinterpret_cast<void*>(ctx.esi+0x208));
    if(retirement_observer)retirement_observer(ctx.esi);
    if(connection_observers.retiring)connection_observers.retiring(ctx.esi);
}
void destroying(safetyhook::Context& ctx) {
    retire(reinterpret_cast<void*>(ctx.ecx+0x208));
    if(retirement_observer)retirement_observer(ctx.ecx);
    if(connection_observers.retiring)connection_observers.retiring(ctx.ecx);
}
void __fastcall reset(void* slot,void*) {
    retire(slot);
    if(connection_observers.resetting)connection_observers.resetting(reinterpret_cast<std::uintptr_t>(slot));
    reinterpret_cast<void(__thiscall*)(void*)>(originals[3])(slot);
}
}
bool healthy() noexcept{return tracking_healthy.load();}
void set_retirement_observer(Retirement observer) noexcept{retirement_observer=observer;}
void set_connection_observers(ConnectionObservers observers) noexcept{connection_observers=observers;}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    (void)callback_state(); // Allocate before any hook can become active.
    module_base=base;
    return {
        {"close_session_stop",0x14d84,{0xc7,0x86,0x30,0x09,0,0,0x03,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(stopping)},
        {"close_service_destroy",0x141b0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(destroying)},
        {"close_capture",0x1e2f0,{0x89,0x45,0xec,0xc7,0x45,0xfc,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(constructed)},
        {"close_copy",0x238e0,{0x55,0x8b,0xec,0x8b,0x45,0x08},HookKind::inline_hook,reinterpret_cast<void*>(copy),&originals[0]},
        {"close_invoke",0x237f0,{0x55,0x8b,0xec,0x83,0xec,0x08},HookKind::inline_hook,reinterpret_cast<void*>(invoke),&originals[1]},
        {"close_delete",0x22ff0,{0x55,0x8b,0xec,0x80,0x7d,0x08,0},HookKind::inline_hook,reinterpret_cast<void*>(dispose),&originals[2]},
        {"close_reset",0x20390,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(reset),&originals[3]},
        {"close_after_first_notice",0x23831,{0x8b,0x46,0x08,0x89,0x45,0xf8},HookKind::mid_hook,reinterpret_cast<void*>(checkpoint)},
        {"close_after_second_notice",0x23851,{0x8b,0x36,0x3b,0xf7,0x75,0xbd},HookKind::mid_hook,reinterpret_cast<void*>(checkpoint)},
        {"close_before_reset",0x238b2,{0x8b,0x4b,0x04,0x81,0xc1,0x08,0x02,0,0},HookKind::mid_hook,reinterpret_cast<void*>(checkpoint)}
    };
}
}
