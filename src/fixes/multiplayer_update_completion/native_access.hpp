#pragma once
#include "member_snapshot.hpp"
#include <windows.h>

namespace rf::multiplayer_update_completion {
// Same-process x86 access only; caller has already established the live epoch
// and owning thread. No native object or event pointer is retained here.
class NativeAccess {
public:
    struct Capture { std::uint32_t proxy, expected; bool chat; };
    struct Completion { std::int32_t dispatcher; std::optional<std::int32_t> sdk; };
    explicit NativeAccess(std::uint32_t base):base_(base){if(!base)throw std::invalid_argument("missing proxy base");}
    static bool read(std::uint32_t address,void* out,std::size_t size)noexcept{
        SIZE_T count{};
        return address && size && size<=UINT32_MAX && address<=UINT32_MAX-(size-1)
            && ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),out,size,&count) && count==size;
    }
    template<class T> static T field(std::uint32_t object,std::uint32_t offset){
        T value{};
        if(!object || object>UINT32_MAX-offset || !read(object+offset,&value,sizeof(value)))
            throw std::runtime_error("unreadable update state");
        return value;
    }
    Capture capture(void* callback)const{
        auto p=reinterpret_cast<std::uint32_t>(callback);
        if(field<std::uint32_t>(p,0)!=base_+0x9c71c)throw std::runtime_error("unexpected update callback type");
        return {field<std::uint32_t>(p,8),field<std::uint32_t>(p,0x3c),field<unsigned char>(p,0x38)!=0};
    }
    Completion completion(void** event,std::int32_t* result,std::uint32_t expected_handle)const{
        auto status=field<std::int32_t>(reinterpret_cast<std::uint32_t>(result),0);
        if(status<0)return {status,std::nullopt}; // Timeout has no SDK event.
        auto p=field<std::uint32_t>(reinterpret_cast<std::uint32_t>(event),0);
        if(field<std::uint32_t>(p,0)!=8 || !expected_handle || field<std::uint32_t>(p,8)!=expected_handle)
            throw std::runtime_error("update event identity differs");
        return {status,field<std::int32_t>(p,4)};
    }
    std::uint32_t handle(std::uint32_t proxy)const{return field<std::uint32_t>(proxy,0x46c);}
    std::optional<std::uint32_t> version(std::uint32_t proxy)const{return member_version(proxy,read);}
    void clear_pending(std::uint32_t proxy,std::uint32_t expected_handle)const{
        if(!expected_handle || handle(proxy)!=expected_handle || proxy>UINT32_MAX-0x498)
            throw std::runtime_error("lobby changed before pending clear");
        const unsigned char zero=0;SIZE_T count{};
        if(!WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(proxy+0x498),&zero,1,&count)||count!=1)
            throw std::runtime_error("cannot clear update pending flag");
    }
    // Invoke only after the controller has claimed a CURRENT request. This skips
    // the original stale-version check and does NOT clear pending again on poll.
    void deliver(void* retained_callback,std::int32_t result)const{
        capture(retained_callback); // Validate the privately owned outer type.
        auto p=reinterpret_cast<std::uint32_t>(retained_callback);
        auto inner=field<std::uint32_t>(p,0x34);
        auto vt=field<std::uint32_t>(inner,0);
        auto function=field<std::uint32_t>(vt,8);
        if(!function)throw std::runtime_error("empty update result receiver");
        using Call=void(__thiscall*)(void*,std::int32_t*);
        reinterpret_cast<Call>(function)(reinterpret_cast<void*>(inner),&result);
    }
private:
    const std::uint32_t base_;
};
}
