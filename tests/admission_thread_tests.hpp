#pragma once
#include "fixes/multiplayer_lobby_admission/thread_bound.hpp"
#include <barrier>
#include <thread>
inline bool admission_thread_contracts() {
    using namespace rf::multiplayer_creation_attempt;
    using Bound=rf::multiplayer_lobby_admission::ThreadBoundRecovery;
    auto root=[](unsigned n){return std::make_shared<Attempt>(n,0x12340000);};
    EntityKey key{"player","type"};
    const auto bootstrap=GetCurrentThreadId();
    Bound delayed(nullptr,nullptr);
    delayed.event(0,nullptr);delayed.retiring(0x12340000);delayed.cleared({});
    if(delayed.owner_thread() || !delayed.healthy() || delayed.recover({}) || delayed.clearing(0,0))return false;
    unsigned long worker_id{};bool worker_ok{};
    std::thread worker([&]{
        worker_id=GetCurrentThreadId();
        auto a=root(1);delayed.started(a);delayed.started(a);
        delayed.retiring(a->service);delayed.started(root(2));
        worker_ok=delayed.healthy() && delayed.owner_thread()==worker_id;
    });worker.join();
    if(!worker_ok || worker_id==bootstrap)return false;
    delayed.event(0,nullptr);
    if(delayed.healthy() || delayed.owner_thread()!=worker_id || delayed.recover({}))return false;
    Bound invalid(nullptr,nullptr);invalid.started({});invalid.started(root(1));
    if(invalid.healthy() || invalid.owner_thread())return false;
    Bound missing(nullptr,nullptr);missing.accepted(root(1),key,1);missing.started(root(2));
    if(missing.healthy() || missing.owner_thread())return false;
    Bound raced(nullptr,nullptr);std::barrier barrier(2);unsigned long ids[2]{};
    auto enter=[&](unsigned i){ids[i]=GetCurrentThreadId();barrier.arrive_and_wait();raced.started(root(i+1));barrier.arrive_and_wait();};
    std::thread first(enter,0),second(enter,1);first.join();second.join();
    if(raced.healthy() || ids[0]==ids[1] || (raced.owner_thread()!=ids[0] && raced.owner_thread()!=ids[1]))return false;
    Bound retired(nullptr,nullptr);auto a=root(1);retired.started(a);
    std::thread retire([&]{retired.retiring(a->service);});retire.join();
    // Deliberately invalid native addresses must remain untouched after revoke.
    a->bind_handle(17);retired.accepted(a,key,1);retired.cleared(a);retired.started(root(2));
    if(retired.healthy() || retired.owner_thread()!=bootstrap || retired.clearing(a->service+0x2c8,17) || retired.recover({}))return false;
    Bound wrong_accept(nullptr,nullptr);wrong_accept.started(root(1));
    std::thread accept([&]{wrong_accept.accepted(root(1),key,1);});accept.join();
    if(wrong_accept.healthy())return false;
    std::cout<<"PASS admission delayed thread binding: bootstrap idle, native caller ownership, repeat/new roots, cross-thread event/accept/retirement, racing roots, invalid/missing root and no native access after revoke. Candidate only.\n";
    return true;
}
