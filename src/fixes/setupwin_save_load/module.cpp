#include "core/module.hpp"
#include "core/platform.hpp"
#include "game/ee2024/save_load_guards.hpp"
#include "attempt.hpp"
#include "game/ee2024/save_load_adapter.hpp"
namespace rf::save_load {
namespace {
std::uintptr_t base=0;
void* original_open=nullptr;
template<class T> T& field(std::uintptr_t address) { return *reinterpret_cast<T*>(address); }
std::uintptr_t game() { return field<std::uintptr_t>(base+0x8061ec); }

int __fastcall open_save(void* setup,void*) {
    const bool multiplayer=(field<std::uint8_t>(game()+0x820)&4)!=0;
    if(multiplayer) runtime_event("setupwin_save_load: begin native multiplayer save validation");
    return invoke_with_attempt(setup,reinterpret_cast<OpenSave>(original_open),multiplayer);
}
void defer_mod(safetyhook::Context& context) {
    auto attempt=current;
    if(!attempt || attempt->phase!=Phase::reading) return;
    // Require the exact metadata caller and owning SetupWin; unrelated readers stay native.
    if(field<std::uintptr_t>(context.ebp+4)!=base+0x1bdb27) return;
    auto parent=field<std::uintptr_t>(context.ebp);
    // walk_data reuses its -0x28 local for the Workshop ID. Match the DataWalk argument instead.
    if(field<void*>(parent-0x28)!=attempt->setup || field<std::uintptr_t>(context.ebp+8)!=parent-0x120) return;
    attempt->frame=parent;
    attempt->package=reinterpret_cast<void*>(context.edi);
    attempt->phase=Phase::deferred;
    context.eip=base+0x1d6fd0;
    runtime_event("setupwin_save_load: complete mod transition deferred; native metadata cleanup retained");
}
void participants_passed(safetyhook::Context& context) {
    auto attempt=current;
    if(!attempt || attempt->phase!=Phase::deferred || attempt->frame!=context.ebp) return;
    attempt->phase=Phase::committing;
    runtime_event("setupwin_save_load: native participant checks passed; executing original mod transition");
    ee2024::SaveModAdapter(base).commit(attempt->package);
    attempt->phase=Phase::committed;
    runtime_event("setupwin_save_load: mod transition complete; accepted path continues natively (not independently repaired)");
}
}
ModuleCheck check(const BuildIdentity& identity) {
    if(!is_ee2024(identity)) return {Status::unsupported_build,"Unsupported build"};
    return {Status::ok,"Experimental early native participant check; accepted UI path remains separate"};
}
std::vector<HookRequest> hooks_at(std::uintptr_t host_base) {
    base=host_base;
    verify_native_guards(base);
    return {
        {"open_save_scope",0x1bd880,{0x53,0x8b,0xdc,0x83,0xec,0x08},HookKind::inline_hook,reinterpret_cast<void*>(open_save),&original_open},
        {"defer_mod_transition",0x1d6f3f,{0xe8,0xcc,0xcc,0x44,0x00},HookKind::mid_hook,reinterpret_cast<void*>(defer_mod)},
        {"participant_checks_passed",0x1bdea8,{0x66,0x83,0xb9,0x1c,0x05,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(participants_passed)}
    };
}
std::vector<HookRequest> hooks(const BuildIdentity&) { return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr))); }
#ifdef RONFIXES_TESTING
void test_defer(safetyhook::Context& context) { defer_mod(context); }
#endif
}
