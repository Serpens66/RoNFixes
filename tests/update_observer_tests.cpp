#include "fixes/multiplayer_update_completion/observer.hpp"
#include <array>
#include <cstring>
#include <iostream>
using namespace rf::multiplayer_update_completion;
unsigned live,calls;std::int32_t received;std::uint64_t now;bool throw_receiver;
std::vector<std::string> traces;
void trace_sink(std::string_view message)noexcept{try{traces.emplace_back(message);}catch(...){std::terminate();}}
bool logged(std::string_view part){return std::any_of(traces.begin(),traces.end(),[&](const auto& line){return line.find(part)!=line.npos;});}
void check(bool value){if(!value)throw std::runtime_error("update observer integration");}
void __fastcall receiver(void*,void*,std::int32_t* value){++calls;received=*value;if(throw_receiver)throw 42;}
void* __fastcall copy(void* source,void*,void*){auto result=new unsigned char[64];memcpy(result,source,64);++live;return result;}
void __fastcall destroy(void* p,void*,unsigned flag){if(flag!=1)std::terminate();--live;delete[] static_cast<unsigned char*>(p);}
CallbackOwner retain(void* p){return CallbackOwner(p,reinterpret_cast<CallbackOwner::Copy>(copy),reinterpret_cast<CallbackOwner::Destroy>(destroy));}
std::uint64_t clock_now(){return now;}
template<class T,std::size_t N>void put(std::array<unsigned char,N>& object,unsigned offset,T value){memcpy(object.data()+offset,&value,sizeof(value));}
struct Fixture{
    std::array<unsigned char,0x4a0> proxy{};
    std::array<unsigned char,0xf8> head{},node{};
    std::array<unsigned char,64> callback{};
    std::array<unsigned char,24> event{};
    void* table[3]{nullptr,nullptr,reinterpret_cast<void*>(receiver)};
    void** inner=table;
    Observer observer{0x10000000,retain,clock_now,trace_sink};
    std::uint32_t address(){return reinterpret_cast<std::uint32_t>(proxy.data());}
    Fixture(){
        calls=0;now=1;throw_receiver=false;traces.clear();
        observer.constructed(address());auto attempt=observer.begin(address());check(attempt.has_value());
        put(proxy,0x474,1u);observer.incremented(address());put(proxy,0x46c,123u);observer.returned(address(),*attempt,0);
        put(proxy,0x474,2u);observer.incremented(address());proxy[0x498]=1;
        put(proxy,0x1b4,head.data());put(proxy,0x478,"self");put(head,0,node.data());
        memcpy(node.data()+0x94,"self",5);put(node,0xa4,4u);put(node,0xa8,15u);put(node,0xf4,1u);
        put(callback,0,0x1009c71cu);put(callback,8,proxy.data());put(callback,0x3c,2u);put(callback,0x34,&inner);
        put(event,0,8u);put(event,8,123u);observer.captured(callback.data());check(observer.healthy());
    }
    bool complete(std::int32_t sdk=0){put(event,4,sdk);void* p=event.data();std::int32_t status=0x40200;return observer.completion(callback.data(),&p,&status);}
};
int main(){try{
    unsigned cases=0;
    {Fixture f;check(f.complete()&&calls==0&&live==1&&!f.proxy[0x498]);
     check(logged("phase=completion_wait")&&logged("token=1 expected=2 observed_present=1 observed=1"));
     f.observer.destroying(f.callback.data());put(f.node,0xf4,2u);f.proxy[0x498]=1;
     f.observer.after_update(f.proxy.data());check(calls==1&&received==0&&live==0&&f.proxy[0x498]==1&&f.observer.healthy());
     check(logged("phase=poll_deliver")&&logged("observed=2 result=00000000"));++cases;}
    {Fixture f;put(f.proxy,0x1b4,1u);check(f.complete(static_cast<std::int32_t>(0x80004005u)));
     check(calls==1&&received==static_cast<std::int32_t>(0x80004005u)&&live==0&&f.observer.healthy());
     check(logged("phase=completion_deliver")&&logged("sdk_present=1 sdk=80004005"));++cases;}
    {Fixture f;check(f.complete());f.observer.begin(f.address());put(f.proxy,0x46c,0u);put(f.proxy,0x1b4,1u);f.proxy[0x498]=1;
     f.observer.after_update(f.proxy.data());check(!calls&&!live&&f.proxy[0x498]==1&&f.observer.healthy());
     check(logged("phase=poll_discard")&&logged("observed_present=0"));++cases;}
    {Fixture f;f.observer.retiring(f.address());
     check(f.observer.completion(f.callback.data(),reinterpret_cast<void**>(1),reinterpret_cast<std::int32_t*>(1)));
     check(!calls&&f.proxy[0x498]==1&&f.observer.healthy()&&logged("phase=stale"));++cases;}
    {Fixture f;check(f.complete());now=15001;f.observer.after_update(f.proxy.data());
     check(calls==1&&received==static_cast<std::int32_t>(0x80040201u)&&live==0&&f.observer.healthy());
     check(logged("phase=poll_deliver")&&logged("result=80040201"));++cases;}
    {Fixture f;put(f.node,0xf4,2u);throw_receiver=true;bool caught=false;
     try{f.complete();}catch(int n){caught=n==42;}
     check(caught&&calls==1&&!live&&f.observer.healthy());throw_receiver=false;
     check(f.complete()&&calls==1);++cases;}
    {Fixture f;check(f.complete());auto cookie=f.observer.clearing(f.address(),123);check(cookie!=0);
     put(f.proxy,0x46c,0u);put(f.proxy,0x474,0u);f.observer.finished(cookie,true);
     f.observer.after_update(f.proxy.data());check(!calls&&!live&&f.observer.healthy());++cases;}
    check(!live);
    {Fixture f;check(f.complete());
     put(f.proxy,0x474,3u);f.observer.began_frame(0x1000,f.address());
     put(f.proxy,0x46c,0u);f.observer.returned_frame(0x1000,static_cast<std::int32_t>(0x80004005u));
     f.observer.after_update(f.proxy.data());check(!calls&&!live&&f.observer.healthy());
     // Reusing the same stack frame after failure must bind a fresh attempt.
     put(f.proxy,0x474,4u);f.observer.began_frame(0x1000,f.address());
     put(f.proxy,0x46c,456u);f.observer.returned_frame(0x1000,0);
     check(f.observer.healthy());++cases;}
    {Fixture f;
     put(f.proxy,0x474,3u);f.observer.began_frame(0x1000,f.address());
     put(f.proxy,0x474,4u);f.observer.began_frame(0x2000,f.address());
     put(f.proxy,0x46c,456u);f.observer.returned_frame(0x2000,0);
     // An older nested return cannot retire the newer successful attempt.
     f.observer.returned_frame(0x1000,static_cast<std::int32_t>(0x80004005u));
     f.observer.destroying(f.callback.data());put(f.callback,0x3c,4u);f.observer.captured(f.callback.data());
     put(f.event,8,456u);put(f.node,0xf4,4u);
     check(f.complete()&&calls==1&&received==0&&!live&&f.observer.healthy());++cases;}
    std::cout<<"PASS "<<cases<<" concrete observer sequences with real local memory access and compiled x86 receivers; SDK events/copies/lifecycle supplied by test.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
