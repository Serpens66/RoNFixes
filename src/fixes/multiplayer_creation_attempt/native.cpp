#include "core/health.hpp"
#include "native.hpp"
#include "fixes/multiplayer_create_failure_stop/module.hpp"
#include <array>
#include <optional>
#include <stdexcept>
#include <intrin.h>
namespace rf::multiplayer_creation_attempt {
namespace {
CallbackRegistry& callbacks() {
    // Hooks remain installed until process exit; their registry must do so too.
    static auto* state=new CallbackRegistry;
    return *state;
}
std::atomic<bool> tracking_healthy{true};
std::uintptr_t module_base;
CreationObserver* observer{};
ClearBoundaryObserver* clear_boundary_observer{};
AdmissionRetirement admission_retirement{};
JoinBindingObserver* join_binding_observer{};
struct BoundaryEnvironment {
    alignas(16) unsigned char floating[512];DWORD error=GetLastError();
    BoundaryEnvironment(){_fxsave(floating);}
    ~BoundaryEnvironment(){SetLastError(error);_fxrstor(floating);}
};
std::uint64_t begin_boundary(ClearBoundaryObserver* target,std::uintptr_t proxy,std::uintptr_t handle) noexcept {
    BoundaryEnvironment keep;return target->clearing(proxy,handle);
}
void finish_boundary(ClearBoundaryObserver* target,std::uint64_t cookie,bool completed) noexcept {
    BoundaryEnvironment keep;target->finished(cookie,completed);
}
void* originals[10]{};
using Copy = void*(__thiscall*)(void*,void*);
using CallOne = void(__thiscall*)(void*,void*);
using CallThree = void(__thiscall*)(void*,void*,void*,void*);
using Clear = void(__thiscall*)(void*,std::uintptr_t);
using Delete = void(__thiscall*)(void*,unsigned);
std::uintptr_t address(void* p) { return reinterpret_cast<std::uintptr_t>(p); }
template<unsigned Vtable, bool Root, bool NotifyCreation = true>
void constructed(safetyhook::Context& context) {
    if(!tracking_healthy.load()) return;
    try {
        auto object=reinterpret_cast<const std::uintptr_t*>(context.esi);
        if(object[0]!=module_base+Vtable) {rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);return;}
        if constexpr(Root) {
            auto attempt=callbacks().begin(context.esi,object[2]);
            if(!attempt)rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);
            else {
                if(join_binding_observer){BoundaryEnvironment keep;join_binding_observer->started(attempt);}
                if constexpr(NotifyCreation) {if(observer)observer->started(attempt);}
            }
        } else {
            if(!callbacks().inherit(context.esi,object[2])) rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);
        }
    } catch(...) {rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);}
}
void create_returned(safetyhook::Context& context) {
    if(!tracking_healthy.load() || static_cast<std::int32_t>(context.eax)<0) return;
    auto frame=reinterpret_cast<const unsigned char*>(context.ebp);
    if(frame[-0x211]) return; // Chat creation has a separate lifetime.
    try {
        auto callback=*reinterpret_cast<const std::uintptr_t*>(frame+0x44);
        auto attempt=callbacks().find(callback);
        if(!attempt) {rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);return;}
        auto proxy=*reinterpret_cast<const std::uintptr_t*>(frame-0x30);
        auto handle=*reinterpret_cast<const std::uintptr_t*>(proxy+0x46c);
        if(!attempt->bind_handle(handle)) {rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);return;}
        if(observer)observer->bound(attempt,*reinterpret_cast<const EntityKey* const*>(frame-0x220));
    } catch(...) {rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);}
}
void join_returned(safetyhook::Context& context) {
    if(!tracking_healthy.load() || static_cast<std::int32_t>(context.eax)<0)return;
    const auto frame=reinterpret_cast<const unsigned char*>(context.ebp);
    if(frame[0x3c])return; // Chat has separate state and must not bind the game handle.
    try {
        const auto callback=*reinterpret_cast<const std::uintptr_t*>(frame+0x38);
        const auto attempt=callbacks().find(callback);
        const auto proxy=*reinterpret_cast<const std::uintptr_t*>(frame-0x14);
        const auto key=*reinterpret_cast<const EntityKey* const*>(frame-0x28);
        const auto sdk_context=*reinterpret_cast<const std::uintptr_t*>(frame-0xb8);
        if(!attempt || !sdk_context || proxy!=attempt->service+0x2c8 || !key || !key->id || !key->type || !*key->id || !*key->type)
            throw std::runtime_error("Invalid accepted Join identity");
        if(!attempt->bind_handle(*reinterpret_cast<const std::uintptr_t*>(proxy+0x46c)))
            throw std::runtime_error("Conflicting accepted Join handle");
        if(join_binding_observer){BoundaryEnvironment keep;join_binding_observer->accepted(attempt,*key,sdk_context);}
    }catch(...){rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);}
}
void network_assigned(safetyhook::Context& context) {
    if(!tracking_healthy.load() || !observer)return;
    auto attempt=Invocation::current(callbacks());
    if(!attempt || context.eax!=attempt->service+0x208) {rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);return;}
    observer->network_bound(attempt,reinterpret_cast<const std::uintptr_t*>(context.eax));
}
void client_failed(safetyhook::Context&) {
    if(tracking_healthy.load() && observer)observer->client_failed(Invocation::current(callbacks()));
}
void observe_event(safetyhook::Context& context) {
    if(!tracking_healthy.load() || (!observer && !join_binding_observer))return;
    auto proxy=*reinterpret_cast<const std::uintptr_t*>(context.ebp-0x44);
    auto change=*reinterpret_cast<const std::uintptr_t* const*>(context.edi);
    // Both consumers use the same native hook; admission must not replace Create cleanup.
    if(join_binding_observer){BoundaryEnvironment keep;join_binding_observer->event(proxy,change);}
    if(observer)observer->event(proxy,change);
}
void register_copy(void* source,void* destination) noexcept {
    try {
        if(callbacks().find(address(source)) && !callbacks().copy(address(source),address(destination)))
            rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);
    } catch(...) { rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__); }
}
template<unsigned Index>
void* __fastcall copy_callback(void* self,void*,void* storage) {
    // Exceptions from the native constructor propagate without publishing a partial copy.
    auto result=reinterpret_cast<Copy>(originals[Index])(self,storage);
    register_copy(self,result);
    return result;
}
void enter(std::optional<Invocation>& scope,void* self) noexcept {
    try {scope.emplace(callbacks(),address(self));}
    catch(...) {rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);}
}
void __fastcall call_join(void* self,void*,void* result) {
    std::optional<Invocation> scope;enter(scope,self);
    // Join does not use the Create observer. Preserve status, reference arguments,
    // exceptions and native cleanup; the scope only supplies attempt identity.
    reinterpret_cast<CallOne>(originals[9])(self,result);
}
void __fastcall call_pf(void* self,void*,void* result) {
    std::optional<Invocation> scope;enter(scope,self);
    const auto attempt=Invocation::current(callbacks());
    if(tracking_healthy.load() && observer && !observer->accepts(attempt))return;
    const auto status=*static_cast<const std::int32_t*>(result);
    try { reinterpret_cast<CallOne>(originals[3])(self,result); }
    catch(...) {
        // A failing upper error callback must not skip the owned-lobby rollback.
        if(tracking_healthy.load() && observer && status<0)observer->pf_failed(attempt,status);
        throw;
    }
    if(tracking_healthy.load() && observer && status<0)observer->pf_failed(attempt,status);
}
void __fastcall call_party(void* self,void*,void* success,void* descriptor,void* invitation) {
    std::optional<Invocation> scope;enter(scope,self);
    const auto attempt=Invocation::current(callbacks());
    if(tracking_healthy.load() && observer && !observer->accepts(attempt))return;
    const bool succeeded=*static_cast<const unsigned char*>(success)!=0;
    try { reinterpret_cast<CallThree>(originals[4])(self,success,descriptor,invitation); }
    catch(...) {
        // A failing upper error callback must not skip the owned-lobby rollback.
        if(tracking_healthy.load() && observer && !succeeded)observer->party_failed(attempt);
        throw;
    }
    if(tracking_healthy.load() && observer && !succeeded)observer->party_failed(attempt);
}
void __fastcall call_update(void* self,void*,void* result) {
    std::optional<Invocation> scope;enter(scope,self);
    const auto attempt=Invocation::current(callbacks());
    if(tracking_healthy.load() && observer && !observer->accepts(attempt))return;
    const auto status=*static_cast<const std::int32_t*>(result);
    try { reinterpret_cast<CallOne>(originals[5])(self,result); }
    catch(...) {
        // A failing upper error callback must not skip the owned-lobby rollback.
        if(tracking_healthy.load() && observer && status<0)observer->update_failed(attempt,status);
        throw;
    }
    if(tracking_healthy.load() && observer && status<0)observer->update_failed(attempt,status);
}
void __fastcall clear_lobby(void* self,void*,std::uintptr_t handle) {
    // One trampoline serves both consumers; never install a second hook here.
    // Capture the observer and cookie so nested calls cannot overwrite this one.
    auto boundary=clear_boundary_observer;
    const auto cookie=boundary?begin_boundary(boundary,address(self),handle):0;
    auto target=tracking_healthy.load()?observer:nullptr;
    auto attempt=target?target->clearing(address(self),handle):Identity{};
    auto admission=tracking_healthy.load()?join_binding_observer:nullptr;
    Identity admission_attempt;
    if(admission){BoundaryEnvironment keep;admission_attempt=admission->clearing(address(self),handle);}
    // Keep native exceptions visible; a partial clear must never be acknowledged.
    try { reinterpret_cast<Clear>(originals[7])(self,handle); }
    catch(...) {
        if(boundary)finish_boundary(boundary,cookie,false);
        throw;
    }
    if(boundary)finish_boundary(boundary,cookie,true);
    if(target && attempt && tracking_healthy.load())target->cleared(attempt);
    if(admission && admission_attempt && tracking_healthy.load()){BoundaryEnvironment keep;admission->cleared(admission_attempt);}
}
void __fastcall delete_callback(void* self,void*,unsigned deallocate) {
    auto vt=*static_cast<const std::uintptr_t*>(self);
    if(vt==module_base+0x9b310 || vt==module_base+0x9b284 || vt==module_base+0x9b4b4 || vt==module_base+0x9b1dc) {
        try {callbacks().erase(address(self));}
        catch(...) {rf::latch_runtime_failure(tracking_healthy,"creation_callbacks",__func__);}
    }
    reinterpret_cast<Delete>(originals[6])(self,deallocate);
}
}
CallbackRegistry& registry() {return callbacks();}
bool healthy() noexcept {return tracking_healthy.load();}
void set_clear_boundary_observer(ClearBoundaryObserver* value) noexcept {clear_boundary_observer=value;}
void set_observer(CreationObserver* value) noexcept {observer=value;}
void set_join_binding_observer(JoinBindingObserver* value) noexcept {join_binding_observer=value;}
void set_admission_retirement_observer(AdmissionRetirement value) noexcept {admission_retirement=value;}
void notify_service_retiring(std::uintptr_t service) noexcept {
    if(join_binding_observer){BoundaryEnvironment keep;join_binding_observer->retiring(service);}
    if(admission_retirement){BoundaryEnvironment keep;admission_retirement(service);}
    if(clear_boundary_observer){BoundaryEnvironment keep;clear_boundary_observer->service_retiring(service);}
    if(observer)observer->retiring(service);
}
std::vector<HookRequest> event_hooks() {
    return {{"creation_leave_event",0x315d0,{0x8b,0x37,0x8b,0x06,0x83,0xf8,0x0f},HookKind::mid_hook,reinterpret_cast<void*>(observe_event)},
            {"creation_native_clear",0x372f0,{0x55,0x8b,0xec,0x8b,0x45,0x08},HookKind::inline_hook,reinterpret_cast<void*>(clear_lobby),&originals[7]}};
}
std::vector<HookRequest> rollback_hooks_at(std::uintptr_t base) {
    auto result=rf::multiplayer_create_failure_stop::hooks_at(base);
    for(auto part:{callback_hooks_at(base),creation_hooks(),event_hooks()})
        result.insert(result.end(),part.begin(),part.end());
    return result;
}
std::vector<HookRequest> creation_hooks() {
    return {
        {"creation_root",0x1631b,{0x89,0xb5,0x6c,0xff,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(constructed<0x9b310,true>)},
        {"creation_party_child",0x16ab6,{0x89,0x75,0xbc,0xc6,0x45,0xfc,0x0e},HookKind::mid_hook,reinterpret_cast<void*>(constructed<0x9b284,false>)},
        {"creation_update_child",0x16f31,{0x89,0xb5,0xf0,0xfe,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(constructed<0x9b4b4,false>)},
        {"creation_client_failed",0x16958,{0x8b,0x4d,0xec,0x83,0xf9,0x10},HookKind::mid_hook,reinterpret_cast<void*>(client_failed)},
        {"creation_network_assigned",0x168d5,{0x85,0xf6,0x74,0x1f,0x8b,0xc7},HookKind::mid_hook,reinterpret_cast<void*>(network_assigned)},
        {"creation_sdk_return",0x327ff,{0x89,0x85,0xe8,0xfd,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(create_returned)}
    };
}
std::vector<HookRequest> join_tracking_hooks() {
    return {
        {"admission_join_root",0x1744f,{0x89,0x75,0x88,0xc6,0x45,0xfc,0x08},HookKind::mid_hook,reinterpret_cast<void*>(constructed<0x9b1dc,true,false>)},
        {"admission_join_copy",0x24fd0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copy_callback<8>),&originals[8]},
        {"admission_join_invoke",0x24fb0,{0x55,0x8b,0xec,0x8d,0x41,0x38},HookKind::inline_hook,reinterpret_cast<void*>(call_join),&originals[9]},
        {"admission_join_accepted",0x3313c,{0x8b,0xf8,0x85,0xff,0x0f,0x89,0x11,0x01,0x00,0x00},HookKind::mid_hook,reinterpret_cast<void*>(join_returned)}
    };
}
std::vector<HookRequest> callback_hooks_at(std::uintptr_t base) {
    (void)callbacks(); // Fail allocation during preparation, before installation.
    module_base=base;
    return {
        {"creation_copy_pf",0x253a0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copy_callback<0>),&originals[0]},
        {"creation_copy_party",0x25230,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copy_callback<1>),&originals[1]},
        {"creation_copy_update",0x250b0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copy_callback<2>),&originals[2]},
        {"creation_invoke_pf",0x252f0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(call_pf),&originals[3]},
        {"creation_invoke_party",0x25170,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(call_party),&originals[4]},
        {"creation_invoke_update",0x25090,{0x55,0x8b,0xec,0x8b,0x45,0x08},HookKind::inline_hook,reinterpret_cast<void*>(call_update),&originals[5]},
        {"creation_delete",0x23a10,{0x55,0x8b,0xec,0x56,0x8b,0xf1},HookKind::inline_hook,reinterpret_cast<void*>(delete_callback),&originals[6]}
    };
}
}
