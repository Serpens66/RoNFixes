#include "fixes/multiplayer_update_completion/native.hpp"
#include <windows.h>
#include <array>
#include <cstring>
#include <iostream>
namespace update=rf::multiplayer_update_completion;
void check(bool value){if(!value)throw std::runtime_error("update native adapter");}
unsigned copies,deletes,invokes,pumps;
bool fail_copy,fail_pump;
void* __fastcall original_copy(void* self,void*,void*) {
    if(fail_copy)throw 42;
    auto p=new unsigned char[64];std::memcpy(p,self,64);++copies;SetLastError(101);return p;
}
void __fastcall original_delete(void* self,void*,unsigned release){++deletes;if(release)delete[] static_cast<unsigned char*>(self);}
void __fastcall original_invoke(void*,void*,void**,std::int32_t*){++invokes;}
void __fastcall original_pump(void*,void*){++pumps;if(fail_pump)throw 43;}
struct Observer:update::NativeObserver {
    unsigned captured_count{},copied_count{},destroyed_count{},completed_count{},drained{};
    bool consume{},throw_receiver{};
    void captured(void*) noexcept override{++captured_count;SetLastError(999);}
    void copied(void*,void*) noexcept override{++copied_count;SetLastError(999);}
    void destroying(void*) noexcept override{++destroyed_count;}
    bool completion(void*,void**,std::int32_t*) override {++completed_count;if(throw_receiver)throw 44;return consume;}
    void after_update(void*) override{++drained;}
};
int main(){try{
    Observer observer;constexpr std::uintptr_t base=0x10000000;
    update::prepare_native(base,&observer);update::prepare_native(base,&observer);
    auto requests=update::native_hooks();check(requests.size()==5);
    void* originals[]={reinterpret_cast<void*>(original_copy),reinterpret_cast<void*>(original_invoke),reinterpret_cast<void*>(original_delete),reinterpret_cast<void*>(original_pump)};
    for(unsigned i=1;i<5;++i)*requests[i].original_out=originals[i-1];
    auto copy=reinterpret_cast<void*(__fastcall*)(void*,void*,void*)>(requests[1].destination);
    auto invoke=reinterpret_cast<void(__fastcall*)(void*,void*,void**,std::int32_t*)>(requests[2].destination);
    auto destroy=reinterpret_cast<void(__fastcall*)(void*,void*,unsigned)>(requests[3].destination);
    auto pump=reinterpret_cast<void(__fastcall*)(void*,void*)>(requests[4].destination);
    alignas(4) std::array<unsigned char,64> object{};
    auto vt=base+0x9c71c;std::memcpy(object.data(),&vt,4);
    safetyhook::Context context{};context.edi=reinterpret_cast<std::uintptr_t>(object.data());
    SetLastError(77);reinterpret_cast<safetyhook::MidHookFn>(requests[0].destination)(context);
    check(observer.captured_count==1 && GetLastError()==77);
    auto clone=copy(object.data(),nullptr,nullptr);
    check(copies==1 && observer.copied_count==1 && GetLastError()==101);
    void* event=nullptr;std::int32_t status=static_cast<std::int32_t>(0x80040201u);
    invoke(clone,nullptr,&event,&status);check(invokes==1&&observer.completed_count==1);
    observer.consume=true;invoke(clone,nullptr,&event,&status);check(invokes==1&&observer.completed_count==2);
    destroy(clone,nullptr,1);check(deletes==1&&observer.destroyed_count==1);
    // Private delayed copy uses native ownership, without inventing a dispatcher binding.
    {auto retained=update::retain_native(object.data());check(copies==2&&observer.copied_count==1);}
    check(deletes==2&&observer.destroyed_count==1);
    object[0x38]=1;
    clone=copy(object.data(),nullptr,nullptr);invoke(clone,nullptr,&event,&status);destroy(clone,nullptr,1);
    check(invokes==2&&observer.copied_count==1&&observer.completed_count==2&&observer.destroyed_count==1);
    // Shared destructor receives another callback type; observer must ignore it.
    vt=base+0x9c000;std::memcpy(object.data(),&vt,4);destroy(object.data(),nullptr,0);
    check(observer.destroyed_count==1);
    fail_copy=true;bool caught=false;try{copy(object.data(),nullptr,nullptr);}catch(int e){caught=e==42;}
    check(caught&&observer.copied_count==1);fail_copy=false;
    pump(nullptr,nullptr);check(pumps==1&&observer.drained==1);
    fail_pump=true;caught=false;try{pump(nullptr,nullptr);}catch(int e){caught=e==43;}
    check(caught&&pumps==2&&observer.drained==1);
    vt=base+0x9c71c;std::memcpy(object.data(),&vt,4);object[0x38]=0;
    observer.throw_receiver=true;caught=false;try{invoke(object.data(),nullptr,&event,&status);}catch(int e){caught=e==44;}
    check(caught&&invokes==2);
    check(!update::reset_native_preparation(&observer));
    std::cout<<"PASS native adapter forwarding: capture/copy/consume/fallback/delete, chat and shared type, private ownership, LastError, original and receiver exceptions. Original functions replaced by compiled x86 stubs.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
