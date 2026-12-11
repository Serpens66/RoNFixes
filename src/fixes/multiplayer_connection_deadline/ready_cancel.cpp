#include "ready_cancel.hpp"
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_connection_deadline {
thread_local ReadyCancellation* ReadyCancellation::current_{};
ReadyCancellation::ReadyCancellation(void* window,Validator validator)
    :window_(window),validator_(validator),previous_(current_) {
    if(!window || !validator)throw std::logic_error("Missing Ready cancellation identity validator");
    current_=this;
}
ReadyCancellation::~ReadyCancellation() noexcept {current_=previous_;}
bool ReadyCancellation::applies(void* window) noexcept {return current_ && current_->window_==window;}
bool ReadyCancellation::valid() noexcept {return current_ && current_->validator_(current_->window_);}
bool ReadyCancellation::blocks_timer(void* window) noexcept {
    // A nested recovery must not expose timers belonging to a suspended outer one.
    for(auto p=current_;p;p=p->previous_)if(p->window_==window)return true;
    return false;
}
namespace {
std::uintptr_t base{};
void* original_timer{};
void __fastcall on_timer(void* window,void*,int id) {
    // Time::stop drains queued callbacks. During recovery, only this window's
    // Ready/countdown progression is suppressed; Apply and UI cooldowns remain.
    if(ReadyCancellation::blocks_timer(window) && (id==0 || id==2))return;
    reinterpret_cast<void(__thiscall*)(void*,int)>(original_timer)(window,id);
}
void resume_cancel(safetyhook::Context& context) {
    auto window=reinterpret_cast<void*>(context.ebx);
    // Timer stop/start can dispatch queued work. Do not resume native UI/send
    // actions after that work retires the session being cancelled.
    if(ReadyCancellation::applies(window) && !ReadyCancellation::valid())
        context.eip=static_cast<std::uint32_t>(base+0x1c5b3a);
}
void resume_countdown(safetyhook::Context& context) {
    auto window=reinterpret_cast<void*>(context.edi);
    // CancelGameStart may synchronously stop a timer and dispatch queued work.
    // Keep the local String cleanup; only subsequent lobby/UI mutations are skipped.
    if(ReadyCancellation::applies(window) && !ReadyCancellation::valid()) {
        context.esi=0;
        context.eip=static_cast<std::uint32_t>(base+0x1bc983);
    }
}
void cancel_only(safetyhook::Context& context) {
    void* window{};
    std::memcpy(&window,reinterpret_cast<void*>(context.ebp-0x20),sizeof(window));
    if(!ReadyCancellation::applies(window))return;
    // This is after local ID matching and temporary-string destruction, before
    // file-transfer validation. A zero Ready byte must remain zero in recovery.
    if(!ReadyCancellation::valid() ||
       *reinterpret_cast<const unsigned char*>(context.eax+context.ecx+0x3a)==0)
        context.eip=static_cast<std::uint32_t>(base+0x1c5b3a);
}
}
bool recover_interrupted(void* window,ReadyCancellation::Validator validator) {
    if(!base || !window || !validator)throw std::logic_error("Missing recovery context");
    if(ReadyCancellation::blocks_timer(window) || !validator(window))return false;
    ReadyCancellation scope(window,validator);
    using Timer=void(__thiscall*)(void*);
    using Action=int(__thiscall*)(void*,int);
    auto bytes=static_cast<unsigned char*>(window);
    auto stop=reinterpret_cast<Timer>(base+0x1382e0);
    // Both timers belong to this SetupWin. Stopping them also drains queued work;
    // the scope suppresses Ready/countdown progress and the validator guards reuse.
    stop(bytes+0x25a4);
    if(!validator(window))return false;
    stop(bytes+0x33e8);
    if(!validator(window))return false;
    reinterpret_cast<Action>(base+0x1c5920)(window,-1);
    if(!validator(window))return false;
    reinterpret_cast<Action>(base+0x1bc400)(window,-1);
    if(!validator(window))return false;
    // Countdown cancellation disables Start. Preserve native cooldown and pending
    // operation checks rather than enabling the button unconditionally.
    reinterpret_cast<Timer>(base+0x1381d0)(bytes+0x3420);
    if(!validator(window))return false;
    const int idle=0;
    std::memcpy(bytes+0x1f2c,&idle,sizeof(idle));
    return true;
}
std::vector<HookRequest> ready_cancel_hooks(std::uintptr_t executable) {
    if(!executable)throw std::logic_error("Missing Ready cancellation executable");
    base=executable;
    auto relocated=static_cast<std::uint32_t>(base+0x6d49b8);
    std::vector<std::uint8_t> after_cancel{0xba,0,0,0,0};
    std::memcpy(after_cancel.data()+1,&relocated,4);
    return {{"connection_ready_cancel_only",0x1c5a1f,{0x80,0x7c,0x01,0x3a,0x00},HookKind::mid_hook,reinterpret_cast<void*>(cancel_only)},
        {"connection_recovery_timer_guard",0x1c31f0,{0x55,0x8b,0xec,0x8b,0x45,0x08},HookKind::inline_hook,reinterpret_cast<void*>(on_timer),&original_timer},
        {"connection_ready_after_stop",0x1c5ab7,{0x8d,0x8b,0x20,0x34,0x00,0x00},HookKind::mid_hook,reinterpret_cast<void*>(resume_cancel)},
        {"connection_countdown_after_cancel",0x1bc858,after_cancel,HookKind::mid_hook,reinterpret_cast<void*>(resume_countdown)},
        {"connection_ready_after_start",0x1c5ac7,{0x8d,0x8b,0xd4,0x25,0x00,0x00},HookKind::mid_hook,reinterpret_cast<void*>(resume_cancel)}};
}
}
