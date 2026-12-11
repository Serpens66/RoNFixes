#include "fixes/multiplayer_rejoin_guard/tracking.hpp"
#include <windows.h>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace rf::multiplayer_rejoin_guard;
void require(bool b){if(!b)throw std::runtime_error("rejoin connection ownership");}
int main(){try {
    std::uintptr_t vtable[3]{},clientA{},clientB{},blockA[4]{reinterpret_cast<std::uintptr_t>(vtable),1,1,reinterpret_cast<std::uintptr_t>(&clientA)},blockB[4]{reinterpret_cast<std::uintptr_t>(vtable),1,1,reinterpret_cast<std::uintptr_t>(&clientB)};
    std::uintptr_t service[0x240/4]{};auto s=reinterpret_cast<std::uintptr_t>(service);auto slot=service+0x208/4;
    slot[0]=blockA[3];slot[1]=reinterpret_cast<std::uintptr_t>(blockA);
    {
        Tracking tracking(GetCurrentThreadId(),reinterpret_cast<std::uintptr_t>(vtable));
        auto retry=tracking.root(1,s);require(retry&&blockA[2]==2);
        require(tracking.copy(2,1)&&tracking.erase(1));require(tracking.find(2)==retry&&retry->enter()&&!retry->enter());
        auto result=tracking.child(3,retry);require(result&&result->enter());
        auto flush=tracking.child(4,result);require(flush&&flush->enter());
        require(tracking.erase(2)&&tracking.erase(3)&&tracking.erase(4));
        // The active flush is retained locally after all native copies vanished.
        require(tracking.retire(s)&&!flush->current()&&!retry->current());
        auto reused=tracking.root(5,s);require(reused&&reused->current()&&!retry->current());
        require(tracking.copy(6,5));require(reused->enter()&&!tracking.find(6)->enter());
        slot[0]=blockB[3];slot[1]=reinterpret_cast<std::uintptr_t>(blockB);
        require(!reused->current());auto replacement=tracking.root(7,s);require(replacement&&replacement->current());
        require(!tracking.child(8,reused));require(tracking.copy(9,5)&&!tracking.find(9)->current());
        bool rejected=false;std::thread foreign([&]{rejected=!replacement->current()&&!replacement->enter()&&!tracking.retire(s)&&!tracking.find(7)&&!tracking.root(10,s);});foreign.join();require(rejected&&replacement->current());
        require(tracking.retire(s)&&!replacement->current());slot[0]=slot[1]=0;require(!tracking.root(11,s));
    }
    require(blockA[2]==1&&blockB[2]==1);
    std::cout<<"PASS rejoin ownership: copy/move identity, one-shot invocation, child chain, retirement during active invocation, same-client reuse, replacement, stale copy, wrong thread, empty slot and balanced weak pins. No native hooks installed.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
