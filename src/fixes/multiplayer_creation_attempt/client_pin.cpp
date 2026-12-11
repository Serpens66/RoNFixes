#include "client_pin.hpp"
#include <windows.h>
#include <limits>
namespace rf::multiplayer_creation_attempt {
bool ClientPin::on_thread() const noexcept {return thread_ && GetCurrentThreadId()==thread_;}
bool ClientPin::bind(const std::uintptr_t* slot) noexcept {
    if(!on_thread() || !slot || !slot[0] || !slot[1] || !vtable_)return false;
    if(control_)return matches(slot);
    auto block=reinterpret_cast<const std::uintptr_t*>(slot[1]);
    auto strong=reinterpret_cast<volatile long*>(slot[1]+4);
    auto weak=reinterpret_cast<volatile long*>(slot[1]+8);
    if(block[0]!=vtable_ || block[3]!=slot[0] || InterlockedCompareExchange(strong,0,0)<=0)return false;
    auto count=InterlockedCompareExchange(weak,0,0);
    for(;;) {
        if(count<=0 || count==std::numeric_limits<long>::max())return false;
        auto observed=InterlockedCompareExchange(weak,count+1,count);
        if(observed==count)break;
        count=observed;
    }
    object_=slot[0];control_=slot[1];return true;
}
bool ClientPin::matches(const std::uintptr_t* slot) const noexcept {
    return on_thread() && control_ && slot && slot[0]==object_ && slot[1]==control_
        && InterlockedCompareExchange(reinterpret_cast<volatile long*>(control_+4),0,0)>0;
}
ClientPin::~ClientPin() {
    if(!control_)return;
    if(InterlockedDecrement(reinterpret_cast<volatile long*>(control_+8))==0) {
        auto table=*reinterpret_cast<const std::uintptr_t* const*>(control_);
        reinterpret_cast<void(__thiscall*)(void*)>(table[1])(reinterpret_cast<void*>(control_));
    }
}
}
