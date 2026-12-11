#include "fixes/multiplayer_connection_deadline/module.hpp"
#include "fixes/multiplayer_connection_deadline/deadline.hpp"
#include "fixes/multiplayer_connection_deadline/ready_cancel.hpp"
#include <Windows.h>
#include <array>
#include <cstring>
#include <stdexcept>
#include <cstdio>
using namespace rf::multiplayer_connection_deadline;
static unsigned snapshots;
static std::optional<rf::multiplayer_start_attempt::Context> synthetic_session(std::uintptr_t window) noexcept {
    ++snapshots;
    return rf::multiplayer_start_attempt::Context{1,window,L"a"};
}
using Invoke=int(__fastcall*)(void*,void*);
static Invoke invoke_predicate;
static std::uint64_t tick;
static std::uint64_t elapsed;
static bool throws,interrupt_check,retire_check;
static unsigned recoveries;
static bool recovery_observer(void* w,bool(*valid)(void*) noexcept){
    if(!valid(w))throw std::runtime_error("recovery identity invalid");
    ++recoveries;return true;
}
static int seen, calls;
static std::uint64_t clock_now(){ SetLastError(456);return tick; }
static int __fastcall native_predicate(void* payload,void*) {
    auto w=*static_cast<void**>(payload);
    std::memcpy(&seen,static_cast<unsigned char*>(w)+0x1f2c,4);
    ++calls;
    return seen==2?0:1;
}
static int __fastcall native_check(void* w,void*) {
    tick+=elapsed;
    SetLastError(123);
    const int result=invoke_predicate(&w,nullptr);
    if(GetLastError()!=123)throw std::runtime_error("last error changed");
    if(interrupt_check)Attempt::interrupt_current(w);
    if(retire_check)Attempt::retire_window(w);
    if(throws)throw 7;
    return result;
}
int main(){
    auto hookspec=hooks(0x400000);
    *hookspec[0].original_out=reinterpret_cast<void*>(native_check);
    *hookspec[1].original_out=reinterpret_cast<void*>(native_predicate);
    auto invoke_check=reinterpret_cast<Invoke>(hookspec[0].destination);
    invoke_predicate=reinterpret_cast<Invoke>(hookspec[1].destination);
    auto old_callback=reinterpret_cast<void(__fastcall*)(void*,void*)>(hookspec[2].destination);
    set_test_clock(clock_now);
    set_test_session_provider(synthetic_session);
    alignas(4) std::array<unsigned char,0x2000> w{};
    unsigned cases=0;
    for(int state:{0,1,2}) for(auto delay:{29999ull,30000ull,30001ull}) {
        std::memcpy(w.data()+0x1f2c,&state,4);
        tick=100;elapsed=delay;calls=0;
        int result=invoke_check(w.data(),nullptr);
        int expected=state==1&&delay>=30000?2:state;
        if(seen!=expected || result!=(expected==2?0:1) || calls!=1)
            throw std::runtime_error("adapter mismatch");
        if(Attempt::poll(w.data(),tick)!=Poll::outside_attempt)
            throw std::runtime_error("scope escaped");
        ++cases;
    }
    throws=true;elapsed=1;
    try { invoke_check(w.data(),nullptr);throw std::runtime_error("exception lost"); }
    catch(int v){if(v!=7)throw;}
    if(Attempt::poll(w.data(),tick)!=Poll::outside_attempt)throw std::runtime_error("unwind leak");
    { // Captured window is deliberately unreadable; the predicate must not use it.
        auto dead=reinterpret_cast<void*>(1);Attempt retired(dead,0);
        Attempt::retire_window(dead);calls=0;
        if(invoke_predicate(&dead,nullptr)!=0 || calls!=0)throw std::runtime_error("retired predicate accessed native state");
        safetyhook::Context c{};c.ebx=1;c.esi=7;c.eip=123;
        reinterpret_cast<safetyhook::MidHookFn>(hookspec[3].destination)(c);
        if(c.esi!=0 || c.eip!=0x5bd005)throw std::runtime_error("retired result not redirected");
    }
    for(bool retired:{false,true})for(unsigned result:{0u,1u}) {
        auto window=reinterpret_cast<void*>(1);Attempt attempt(window,0);
        attempt.bind_session(1,L"a");if(retired)Attempt::retire_window(window);
        safetyhook::Context c{};c.ebx=1;c.eax=result;c.esi=7;c.eip=123;
        reinterpret_cast<safetyhook::MidHookFn>(hookspec[3].destination)(c);
        const bool rejected=retired || result==0;
        if(c.esi!=(rejected?0u:7u) || c.eip!=(rejected?0x5bd005u:123u))
            throw std::runtime_error("modal completion classification");
        if(attempt.interrupted()!=(!retired && result==0))throw std::runtime_error("interruption identity");
    }
    throws=false;elapsed=1;
    int idle=0;std::memcpy(w.data()+0x1f2c,&idle,4);
    auto recovering=reinterpret_cast<void*>(1);
    auto valid=[](void*) noexcept {return true;};
    auto rejected=[&](void* window) {
        const auto before=snapshots;calls=0;
        if(invoke_check(window,nullptr)!=0 || snapshots!=before || calls!=0)
            throw std::runtime_error("recovery reentry accessed session or native state");
    };
    {
        ReadyCancellation outer(recovering,valid);
        rejected(recovering);
        {
            ReadyCancellation inner(w.data(),valid);
            rejected(recovering); // The suspended outer recovery remains protected.
            rejected(w.data());
        }
        calls=0;
        if(invoke_check(w.data(),nullptr)!=1 || calls!=1)
            throw std::runtime_error("foreign window incorrectly blocked");
    }
    {
        ReadyCancellation scope(w.data(),valid);
        rejected(w.data());
    }
    calls=0;
    if(invoke_check(w.data(),nullptr)!=1 || calls!=1)
        throw std::runtime_error("recovery guard escaped scope");
    set_test_recovery_provider(recovery_observer);
    for(bool interrupted:{false,true})for(bool retired:{false,true})for(int state:{0,2}){
        std::memcpy(w.data()+0x1f2c,&state,4);interrupt_check=interrupted;retire_check=retired;recoveries=0;
        const int result=invoke_check(w.data(),nullptr);
        const bool recover=interrupted && !retired;
        if(recoveries!=(recover?1u:0u) || result!=(interrupted?0:(state==2?0:1)))
            throw std::runtime_error("recovery dispatch classification");
        if(Attempt::poll(w.data(),tick)!=Poll::outside_attempt)throw std::runtime_error("recovery attempt leaked");
    }
    interrupt_check=retire_check=false;
    // No callback-object or captured-window access is allowed after retirement.
    old_callback(reinterpret_cast<void*>(1),nullptr);
    old_callback(nullptr,nullptr);
    std::printf("PASS deadline adapters: %u state/timing cases, native exception unwind, two unreadable callback objects\n",cases);
}
