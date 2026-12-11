#include "fixes/multiplayer_creation_attempt/native.hpp"
#include <windows.h>
#include <iostream>
#include <stdexcept>
namespace creation=rf::multiplayer_creation_attempt;
using Clear=void(__fastcall*)(void*,void*,std::uintptr_t);
Clear dispatch;
unsigned calls,depth;
bool nested,fail;
struct Observer final:creation::ClearBoundaryObserver {
    std::vector<std::uint64_t> events;
    std::uint64_t next{};
    std::uintptr_t retired{};
    Observer(){events.reserve(32);}
    std::uint64_t clearing(std::uintptr_t proxy,std::uintptr_t handle) noexcept override {
        if(proxy!=123 || handle!=456)std::terminate();
        auto token=++next;events.push_back(token);SetLastError(999);return token;
    }
    void finished(std::uint64_t cookie,bool completed) noexcept override {
        events.push_back(cookie+(completed?100:200));SetLastError(999);
    }
    void service_retiring(std::uintptr_t service)noexcept override{retired=service;SetLastError(999);}
};
void __fastcall original(void* self,void*,std::uintptr_t handle) {
    ++calls;
    if(nested && depth==0){++depth;dispatch(self,nullptr,handle);--depth;}
    SetLastError(101);if(fail)throw 42;
}
void check(bool value){if(!value)throw std::runtime_error("shared clear boundary");}
int main(){try{
    auto requests=creation::event_hooks();
    for(auto& request:requests)if(request.name=="creation_native_clear"){
        *request.original_out=reinterpret_cast<void*>(original);
        dispatch=reinterpret_cast<Clear>(request.destination);
    }
    check(dispatch!=nullptr);
    Observer observer;
    creation::set_clear_boundary_observer(&observer);
    dispatch(reinterpret_cast<void*>(123),nullptr,456);
    check(calls==1 && observer.events==std::vector<std::uint64_t>{1,101});
    check(GetLastError()==101);
    observer.events.clear();nested=true;
    dispatch(reinterpret_cast<void*>(123),nullptr,456);
    check(calls==3 && observer.events==std::vector<std::uint64_t>{2,3,103,102});
    observer.events.clear();nested=false;fail=true;
    bool caught=false;
    try{dispatch(reinterpret_cast<void*>(123),nullptr,456);}catch(int value){caught=value==42;}
    check(caught && calls==4 && observer.events==std::vector<std::uint64_t>{4,204});
    check(GetLastError()==101);
    SetLastError(73);creation::notify_service_retiring(789);
    check(observer.retired==789&&GetLastError()==73);
    observer.events.clear();creation::set_clear_boundary_observer(nullptr);fail=false;
    dispatch(reinterpret_cast<void*>(123),nullptr,456);
    check(calls==5 && observer.events.empty());
    std::cout<<"PASS 4 shared clear-hook scenarios: normal, nested, original exception, unsubscribed.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
