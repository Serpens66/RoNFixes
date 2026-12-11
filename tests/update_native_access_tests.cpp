#include "fixes/multiplayer_update_completion/native_access.hpp"
#include <array>
#include <cstring>
#include <iostream>
using namespace rf::multiplayer_update_completion;
unsigned calls;std::int32_t received;bool throw_receiver;
void __fastcall receiver(void*,void*,std::int32_t* result){++calls;received=*result;if(throw_receiver)throw 42;}
void check(bool b){if(!b)throw std::runtime_error("native update access");}
template<class F>void rejects(F f){bool caught=false;try{f();}catch(const std::runtime_error&){caught=true;}check(caught);}
template<class T,std::size_t N>void put(std::array<unsigned char,N>& object,unsigned offset,T value){memcpy(object.data()+offset,&value,sizeof(value));}
int main(){try{
    static_assert(sizeof(void*)==4);
    NativeAccess access(0x10000000);unsigned cases=0;
    alignas(4) std::array<unsigned char,64> capture{};
    alignas(4) std::array<unsigned char,0x4a0> proxy{};
    alignas(4) std::array<unsigned char,24> event{};
    put(capture,0,0x1009c71cu);put(capture,8,proxy.data());put(capture,0x3c,2u);
    put(proxy,0x46c,123u);proxy[0x498]=1;
    auto c=access.capture(capture.data());check(c.proxy==reinterpret_cast<std::uint32_t>(proxy.data())&&c.expected==2&&!c.chat);++cases;
    put(event,0,8u);put(event,4,static_cast<std::int32_t>(0x80004005u));put(event,8,123u);
    void* pointer=event.data();std::int32_t status=0x40200;
    auto completion=access.completion(&pointer,&status,123);
    check(completion.sdk==static_cast<std::int32_t>(0x80004005u));++cases;
    status=static_cast<std::int32_t>(0x80040201u);
    completion=access.completion(reinterpret_cast<void**>(1),&status,0);
    check(completion.dispatcher==status&&!completion.sdk);++cases;
    status=0x40200;rejects([&]{access.completion(&pointer,&status,124);});
    put(event,0,7u);rejects([&]{access.completion(&pointer,&status,123);});++cases;
    rejects([&]{access.clear_pending(c.proxy,124);});check(proxy[0x498]==1);
    access.clear_pending(c.proxy,123);check(proxy[0x498]==0);++cases;
    void* table[3]{nullptr,nullptr,reinterpret_cast<void*>(receiver)};void** inner=table;
    put(capture,0x34,&inner);proxy[0x498]=1;
    access.deliver(capture.data(),17);check(calls==1&&received==17&&proxy[0x498]==1);++cases;
    throw_receiver=true;bool caught=false;try{access.deliver(capture.data(),-9);}catch(int e){caught=e==42;}
    check(caught&&calls==2&&received==-9&&proxy[0x498]==1);++cases;
    put(capture,0,0u);rejects([&]{access.deliver(capture.data(),0);});check(calls==2);++cases;
    std::cout<<"PASS "<<cases<<" native access scenarios: capture, SDK errors, timeout without event read, event mismatch, pending ownership, direct inner delivery and exceptions. Synthetic local objects.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
