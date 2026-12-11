#include "native.hpp"
#include <windows.h>
#include <intrin.h>
#include <algorithm>
#include <atomic>
#include <stdexcept>

namespace rf::multiplayer_update_completion {
namespace {
std::uintptr_t base{};
NativeObserver* observer{};
void* originals[4]{};
std::atomic<bool> seen{};
using Two=void(__thiscall*)(void*,void**,std::int32_t*);
using Update=void(__thiscall*)(void*);
struct Environment {
    alignas(16) unsigned char floating[512];
    DWORD error=GetLastError();
    Environment(){_fxsave(floating);}
    ~Environment(){SetLastError(error);_fxrstor(floating);}
};
bool game_callback(void* object) noexcept {
    auto bytes=static_cast<const unsigned char*>(object);
    return *reinterpret_cast<const std::uintptr_t*>(bytes)==base+0x9c71c && bytes[0x38]==0;
}
void capture(safetyhook::Context& c) {
    seen.store(true);
    auto object=reinterpret_cast<void*>(c.edi);
    if(game_callback(object)){Environment keep;observer->captured(object);}
}
void* __fastcall copy(void* self,void*,void* storage) {
    seen.store(true);
    // Native constructor retains its full original EH contract.
    auto result=reinterpret_cast<CallbackOwner::Copy>(originals[0])(self,storage);
    if(game_callback(self)){Environment keep;observer->copied(self,result);}
    return result;
}
void __fastcall invoke(void* self,void*,void** event,std::int32_t* result) {
    seen.store(true);
    if(game_callback(self)){
        bool consumed;
        {Environment keep;consumed=observer->completion(self,event,result);}
        if(consumed)return;
    }
    reinterpret_cast<Two>(originals[1])(self,event,result);
}
void __fastcall destroy(void* self,void*,unsigned deallocate) {
    seen.store(true);
    // This native deleter is shared with Create callbacks. Gate by actual type.
    if(game_callback(self)){Environment keep;observer->destroying(self);}
    reinterpret_cast<CallbackOwner::Destroy>(originals[2])(self,deallocate);
}
void __fastcall update(void* self,void*) {
    seen.store(true);
    reinterpret_cast<Update>(originals[3])(self);
    // Includes empty/failed SDK polls. No drain after an exceptional native return.
    Environment keep;observer->after_update(self);
}
}
void prepare_native(std::uintptr_t proxy_base,NativeObserver* value) {
    if(!proxy_base || !value)throw std::invalid_argument("missing update adapter environment");
    if(base){
        if(base==proxy_base && observer==value && !seen.load() &&
            std::all_of(std::begin(originals),std::end(originals),[](void* p){return !p;}))return;
        throw std::logic_error("update adapter already prepared");
    }
    base=proxy_base;observer=value;
}
std::vector<HookRequest> native_hooks() {
    if(!base || !observer)throw std::logic_error("update adapter not prepared");
    return {
        {"update_capture",0x34b32,{0x89,0xbd,0x74,0xfa,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(capture)},
        {"update_copy",0x385e0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copy),&originals[0]},
        {"update_invoke",0x385c0,{0x55,0x8b,0xec,0x8b,0x45,0x0c},HookKind::inline_hook,reinterpret_cast<void*>(invoke),&originals[1]},
        {"update_delete",0x38570,{0x55,0x8b,0xec,0x56,0x8b,0xf1},HookKind::inline_hook,reinterpret_cast<void*>(destroy),&originals[2]},
        {"update_pump",0x31500,{0x53,0x8b,0xdc,0x83,0xec,0x08},HookKind::inline_hook,reinterpret_cast<void*>(update),&originals[3]},
    };
}
bool reset_native_preparation(NativeObserver* value) noexcept {
    if(observer!=value)return observer==nullptr;
    if(seen.load() || std::any_of(std::begin(originals),std::end(originals),[](void* p){return p!=nullptr;}))return false;
    observer=nullptr;base=0;return true;
}
CallbackOwner retain_native(void* callback) {
    if(!originals[0] || !originals[2])throw std::logic_error("missing native ownership trampolines");
    return CallbackOwner(callback,reinterpret_cast<CallbackOwner::Copy>(originals[0]),
                          reinterpret_cast<CallbackOwner::Destroy>(originals[2]));
}
}
