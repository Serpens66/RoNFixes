#include "leave_native.hpp"
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_lobby_admission {
thread_local LeaveScope* LeaveScope::top_{};
namespace { std::atomic<bool> retirement_healthy{true}; }
struct LeaveScope::Registry {std::mutex mutex;LeaveScope* head{};};
LeaveScope::Registry& LeaveScope::registry(){
    // Hooks may run during teardown; avoid destroying their bookkeeping with CRT globals.
    static auto* value=new Registry;
    return *value;
}
void LeaveScope::retire_service(std::uintptr_t service) noexcept {
    if(!service)return;
    try {
        auto& entries=registry();std::lock_guard lock(entries.mutex);
        for(auto* scope=entries.head;scope;scope=scope->global_next_)
            if(scope->identity_ && scope->identity_->service==service)scope->retire();
    }catch(...){retirement_healthy=false;}
}
bool LeaveScope::claim_fallback(const Identity& current) noexcept {
    return retirement_healthy.load() && observation_.claim_fallback(current);
}
LeaveScope::LeaveScope(Identity identity,const Key& member)
 : previous_(top_),identity_(std::move(identity)),member_id_(member.id?member.id:""),
   member_type_(member.type?member.type:""),observation_(identity_) {
    if(member_id_.empty() || member_type_.empty())throw std::invalid_argument("Missing admission member identity");
    // Publish only after both owned strings have been copied and validated.
    auto& entries=registry();std::lock_guard lock(entries.mutex);
    global_next_=entries.head;entries.head=this;top_=this;
}
LeaveScope::~LeaveScope(){
    auto& entries=registry();std::lock_guard lock(entries.mutex);
    auto** link=&entries.head;
    while(*link && *link!=this)link=&(*link)->global_next_;
    if(*link)*link=global_next_;
    top_=previous_;
}
std::int32_t LeaveScope::forward(LeaveScope* scope,const Identity& current,Api api,
    std::uintptr_t proxy,std::uintptr_t handle,const Key* key,void* context) {
    if(!scope)return api(handle,key,context);
    // A null SDK key means all local members; another explicit member is not our leave.
    const bool member_match=!key || (key->id && key->type
        && scope->member_id_==key->id && scope->member_type_==key->type);
    if(!member_match)return forward(scope->previous_,current,api,proxy,handle,key,context);
    return scope->observation_.invoke(current,proxy,handle,reinterpret_cast<std::uintptr_t>(context),[&]{
        return forward(scope->previous_,current,api,proxy,handle,key,context);
    });
}
std::int32_t LeaveScope::dispatch(Api api,std::uintptr_t proxy,std::uintptr_t handle,const Key* key,void* context) {
    if(!top_)return api(handle,key,context);
    // The nearest scope supplies identity; outer scopes also see nested calls for that identity.
    return forward(top_,top_->identity_,api,proxy,handle,key,context);
}
namespace {
std::uintptr_t sdk_slot,continuation;
std::int32_t __fastcall invoke(std::uintptr_t proxy,void*,std::uintptr_t handle,const LeaveScope::Key* key,void* context){
    return LeaveScope::dispatch(*reinterpret_cast<LeaveScope::Api*>(sdk_slot),proxy,handle,key,context);
}
__declspec(naked) void entry(){__asm {
 mov ecx,ebx
 xor edx,edx
 push dword ptr[continuation]
 jmp invoke
}}
}
bool leave_supported(const BuildIdentity& i){
 return i.machine==IMAGE_FILE_MACHINE_I386 && i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc" && i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191" && i.age==1;
}
std::vector<HookRequest> leave_hooks_at(std::uintptr_t base){
 sdk_slot=base+0x981bc;continuation=base+0x32b79;
 std::vector<std::uint8_t> expected{0xff,0x15,0,0,0,0};
 std::memcpy(expected.data()+2,&sdk_slot,4);
 return {{"admission_leave_submission",0x32b73,std::move(expected),HookKind::inline_hook,reinterpret_cast<void*>(entry)}};
}
}
