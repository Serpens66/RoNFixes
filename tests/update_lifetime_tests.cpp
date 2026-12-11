#include "fixes/multiplayer_lobby_admission/composition.hpp"
#include "fixes/multiplayer_lobby_admission/join_bindings.hpp"
#include "fixes/multiplayer_update_completion/lifetime.hpp"
#include <array>
#include <cstring>
#include <iostream>
#include <xmmintrin.h>
using namespace rf::multiplayer_update_completion;
void check(bool value){if(!value)throw std::runtime_error("update lifetime context");}
unsigned delivered;
void __fastcall receiver(void*,void*,std::int32_t* result){check(*result==static_cast<std::int32_t>(0x80004005u));++delivered;}
void* __fastcall copy(void* p,void*,void*){auto q=new unsigned char[64];memcpy(q,p,64);return q;}
void __fastcall destroy(void* p,void*,unsigned){delete[] static_cast<unsigned char*>(p);}
CallbackOwner retain(void* p){return CallbackOwner(p,reinterpret_cast<CallbackOwner::Copy>(copy),reinterpret_cast<CallbackOwner::Destroy>(destroy));}
template<class T>void put(unsigned char* p,unsigned off,T value){memcpy(p+off,&value,sizeof(value));}
int main(){try{
    constexpr std::uint32_t base=0x10000000;
    Observer observer(base,retain);prepare_lifetime(&observer);
    auto hooks=lifetime_hooks();check(hooks.size()==9);
    std::array<unsigned char,0x800> service{},stack{};
    auto proxy=service.data()+0x2c8;
    const auto address=reinterpret_cast<std::uint32_t>(proxy);
    safetyhook::Context c{};c.ebp=reinterpret_cast<std::uint32_t>(stack.data()+0x600);
    auto call=[&](unsigned i){
        const auto before=c;const auto mxcsr=_mm_getcsr();SetLastError(73);
        reinterpret_cast<safetyhook::MidHookFn>(hooks.at(i).destination)(c);
        check(!memcmp(&before,&c,sizeof(c))&&GetLastError()==73&&_mm_getcsr()==mxcsr&&observer.healthy());
    };
    c.ebx=address;call(0);
    // Chat branches must not inspect these deliberately invalid game pointers.
    *reinterpret_cast<unsigned char*>(c.ebp-0x211)=1;c.edi=1;call(2);call(3);
    *reinterpret_cast<unsigned char*>(c.ebp+0x3c)=1;c.esi=1;call(4);call(5);
    *reinterpret_cast<unsigned char*>(c.ebp-0x4f5)=1;c.ecx=1;call(6);
    *reinterpret_cast<unsigned char*>(c.ebp+0x38)=1;c.ebx=1;call(8);
    stack.fill(0);
    put(proxy,0x474,1u);c.edi=address;call(2);
    put(proxy,0x46c,123u);c.eax=0;call(3);
    put(proxy,0x474,2u);c.ecx=address;call(6);
    put(proxy,0x474,3u);c.eax=address;call(7);
    std::array<unsigned char,64> callback{};std::array<unsigned char,24> event{};
    void* table[3]{nullptr,nullptr,reinterpret_cast<void*>(receiver)};void** inner=table;
    put(callback.data(),0,base+0x9c71c);put(callback.data(),8,address);put(callback.data(),0x34,&inner);
    auto capture=[&](unsigned version){put(callback.data(),0x3c,version);observer.captured(callback.data());check(observer.healthy());};
    auto complete=[&](unsigned handle){
        put(event.data(),0,8u);put(event.data(),4,0x80004005u);put(event.data(),8,handle);
        void* ptr=event.data();std::int32_t status=0x40200;
        check(observer.completion(callback.data(),&ptr,&status)&&observer.healthy());
    };
    capture(3);complete(123);check(delivered==1);observer.destroying(callback.data());
    capture(3);c.ebx=address;call(8);
    check(observer.completion(callback.data(),reinterpret_cast<void**>(1),reinterpret_cast<std::int32_t*>(1)));
    observer.destroying(callback.data());
    auto clear=observer.clearing(address,123);put(proxy,0x46c,0u);put(proxy,0x474,0u);observer.finished(clear,true);
    // Join uses ESI and a different chat argument; its own counter starts at one.
    put(proxy,0x474,1u);c.esi=address;call(4);put(proxy,0x46c,456u);c.eax=0;call(5);
    capture(1);complete(456);check(delivered==2);observer.destroying(callback.data());
    rf::multiplayer_creation_attempt::set_clear_boundary_observer(&observer);
    capture(1);rf::multiplayer_creation_attempt::notify_service_retiring(reinterpret_cast<std::uintptr_t>(service.data()));
    check(observer.completion(callback.data(),reinterpret_cast<void**>(1),reinterpret_cast<std::int32_t*>(1)));
    observer.destroying(callback.data());c.ecx=address;call(1);
    // A different native object may later occupy the same address.
    service.fill(0);c.ebx=address;call(0);c.ecx=address;call(1);
    namespace ca=rf::multiplayer_creation_attempt;
    namespace admission=rf::multiplayer_lobby_admission;
    (void)ca::callback_hooks_at(base);auto joining=ca::join_tracking_hooks();
    std::vector<rf::HookRequest> shared{hooks[5],joining[3]};admission::compose_join_return_hooks(shared);check(shared.size()==1);
    unsigned sharedCases=0;
    for(bool chat:{false,true})for(bool accepted:{false,true}){
        service.fill(0);stack.fill(0);c={};c.ebp=reinterpret_cast<std::uint32_t>(stack.data()+0x600);c.ebx=address;call(0);
        admission::JoinBindings bindings;ca::set_join_binding_observer(&bindings);
        unsigned root[24]{};root[0]=base+0x9b1dc;root[2]=reinterpret_cast<unsigned>(service.data());
        ca::Identity attempt;
        if(!chat){c.esi=reinterpret_cast<unsigned>(root);reinterpret_cast<safetyhook::MidHookFn>(joining[0].destination)(c);attempt=ca::registry().find(reinterpret_cast<unsigned>(root));check(attempt&&attempt->service==root[2]);}
        *reinterpret_cast<unsigned char*>(c.ebp+0x3c)=chat;
        put(proxy,0x474,1u);c.esi=chat?1u:address;call(4);
        char memberId[]="member",memberType[]="title_player_account";ca::EntityKey key{memberId,memberType};
        put(reinterpret_cast<unsigned char*>(c.ebp)-0xb8,0,0xabcdefu);
        put(reinterpret_cast<unsigned char*>(c.ebp)+0x38,0,reinterpret_cast<unsigned>(root));
        put(reinterpret_cast<unsigned char*>(c.ebp)-0x14,0,chat?1u:address);
        put(reinterpret_cast<unsigned char*>(c.ebp)-0x28,0,chat?1u:reinterpret_cast<unsigned>(&key));
        put(proxy,0x46c,accepted?789u:0u);c.eax=accepted?0u:0x80004005u;
        auto before=c;auto mxcsr=_mm_getcsr();SetLastError(73);
        reinterpret_cast<safetyhook::MidHookFn>(shared[0].destination)(c);
        check(!memcmp(&before,&c,sizeof(c))&&GetLastError()==73&&_mm_getcsr()==mxcsr&&observer.healthy()&&bindings.healthy()&&ca::healthy());
        auto snapshot=bindings.snapshot(attempt);check(bool(snapshot)==(!chat&&accepted));
        check(bool(observer.epoch(address,789))==(!chat&&accepted));
        if(snapshot){memberId[0]='X';memberType[0]='Y';check(snapshot->context==0xabcdef&&snapshot->id=="member"&&snapshot->type=="title_player_account"&&snapshot->handle==789);capture(1);complete(789);observer.destroying(callback.data());}
        ca::set_join_binding_observer(nullptr);ca::registry().erase(reinterpret_cast<unsigned>(root));c.ecx=address;call(1);++sharedCases;
    }
    check(observer.healthy()&&delivered==3);
    std::cout<<"PASS "<<sharedCases<<" shared Join return cases with actual update Observer and admission JoinBindings; success/failure/chat policy, owned keys, update completion and register/LastError/MXCSR preservation. Synthetic native frames.\n";
    check(!reset_lifetime_preparation(&observer));
    rf::multiplayer_creation_attempt::set_clear_boundary_observer(nullptr);
    std::cout<<"PASS nine lifetime hook contexts: game/chat Create/Join, both updates, Leave, retirement, destruction/address reuse; context, LastError and MXCSR preserved. Synthetic native memory and SDK results.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
