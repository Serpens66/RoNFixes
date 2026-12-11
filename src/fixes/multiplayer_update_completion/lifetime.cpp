#include "lifetime.hpp"
#include <intrin.h>
namespace rf::multiplayer_update_completion {
namespace {
Observer* observer{};std::atomic<bool> seen{};
struct Environment {
    alignas(16) unsigned char floating[512];DWORD error=GetLastError();
    Environment(){_fxsave(floating);seen.store(true);}
    ~Environment(){SetLastError(error);_fxrstor(floating);}
};
bool chat(const safetyhook::Context& c,int offset){return *reinterpret_cast<const unsigned char*>(c.ebp+offset)!=0;}
void constructed(safetyhook::Context& c){Environment keep;observer->constructed(c.ebx);}
void destructed(safetyhook::Context& c){Environment keep;observer->destructed(c.ecx);}
void created(safetyhook::Context& c){Environment keep;if(!chat(c,-0x211))observer->began_frame(c.ebp,c.edi);}
void create_returned(safetyhook::Context& c){Environment keep;if(!chat(c,-0x211))observer->returned_frame(c.ebp,static_cast<std::int32_t>(c.eax));}
void joined(safetyhook::Context& c){Environment keep;if(!chat(c,0x3c))observer->began_frame(c.ebp,c.esi);}
void join_returned(safetyhook::Context& c){Environment keep;if(!chat(c,0x3c))observer->returned_frame(c.ebp,static_cast<std::int32_t>(c.eax));}
void updated(safetyhook::Context& c){Environment keep;if(!chat(c,-0x4f5))observer->incremented(c.ecx);}
void self_cleared(safetyhook::Context& c){Environment keep;observer->incremented(c.eax);}
void leaving(safetyhook::Context& c){Environment keep;if(!chat(c,0x38))observer->retiring(c.ebx);}
}
void prepare_lifetime(Observer* value){
    if(!value)throw std::invalid_argument("missing lifetime observer");
    if(observer && (observer!=value||seen.load()))throw std::logic_error("update lifetime already in use");
    observer=value;
}
std::vector<HookRequest> lifetime_hooks(){
    if(!observer)throw std::logic_error("update lifetime not prepared");
    return {
        {"update_object_constructed",0x13c10,{0x8b,0x4d,0xf4,0x64,0x89,0x0d,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(constructed)},
        {"update_object_destructing",0x13c30,{0x56,0x57,0x8b,0xf9,0x8b,0x87,0xc8,0x04,0,0},HookKind::mid_hook,reinterpret_cast<void*>(destructed)},
        {"update_create_epoch",0x32643,{0x8d,0x85,0x78,0xff,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(created)},
        {"update_create_return",0x32805,{0x85,0xc0,0x0f,0x89,0xc5,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(create_returned)},
        {"update_join_epoch",0x32f0b,{0x0f,0x57,0xc0,0xc7,0x45,0xe4,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(joined)},
        {"update_join_return",0x3313c,{0x8b,0xf8,0x85,0xff,0x0f,0x89,0x11,0x01,0,0},HookKind::mid_hook,reinterpret_cast<void*>(join_returned)},
        {"update_member_increment",0x34a4d,{0x8b,0xb1,0x74,0x04,0,0},HookKind::mid_hook,reinterpret_cast<void*>(updated)},
        {"update_self_increment",0x376a2,{0x8b,0xb8,0x74,0x04,0,0},HookKind::mid_hook,reinterpret_cast<void*>(self_cleared)},
        {"update_matching_leave",0x32a78,{0x8d,0x45,0xbc,0x89,0x5d,0xb4},HookKind::mid_hook,reinterpret_cast<void*>(leaving)},
    };
}
bool reset_lifetime_preparation(Observer* value) noexcept {
    if(observer!=value)return observer==nullptr;
    if(seen.load())return false;
    observer=nullptr;return true;
}
}
