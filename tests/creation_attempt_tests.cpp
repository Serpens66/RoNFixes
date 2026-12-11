#include "fixes/multiplayer_creation_attempt/registry.hpp"
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace rf::multiplayer_creation_attempt;
void require(bool b) {if(!b)throw std::runtime_error("creation identity contract");}
int main() {
 try {
    CallbackRegistry registry, other;
    auto old=registry.begin(0x100,1);require(old && old->generation==1);
    require(registry.copy(0x100,0x200));
    require(!registry.copy(0x100,0x200) && !registry.begin(0x100,1));
    require(old->bind_handle(0x20000026) && old->bind_handle(0x20000026));
    require(!old->bind_handle(0) && !old->bind_handle(0x20000046));
    registry.erase(0x100);
    auto newer=registry.begin(0x100,1);require(newer && newer->generation!=old->generation);
    require(newer->bind_handle(old->handle())); // Handle reuse does not merge generations.
    {
        Invocation late(registry,0x200);
        require(Invocation::current(registry)==old);
        require(registry.inherit(0x300,1) && registry.find(0x300)==old);
        require(!registry.inherit(0x301,2));
        {
            Invocation reentrant(registry,0x100);
            require(registry.inherit(0x400,1) && registry.find(0x400)==newer);
        }
        require(Invocation::current(registry)==old);
        try {Invocation unknown(registry,0x999);require(!registry.inherit(0x500,1));throw 7;}
        catch(int v){require(v==7);}
        require(Invocation::current(registry)==old);
        {Invocation unrelated(other,0x100);require(!registry.inherit(0x500,1));}
        require(Invocation::current(registry)==old);
        registry.erase(0x200);
        require(registry.begin(0x200,1)!=old);
        require(registry.inherit(0x600,1) && registry.find(0x600)==old);
        bool worker_ok=false;
        std::thread worker([&] {
            worker_ok=!Invocation::current(registry) && !registry.inherit(0x700,1);
            Invocation own(registry,0x100);
            worker_ok=worker_ok && registry.inherit(0x700,1) && registry.find(0x700)==newer;
        });
        worker.join();require(worker_ok && Invocation::current(registry)==old);
    }
    require(!Invocation::current(registry) && !registry.inherit(0x800,1));
    require(!registry.copy(0x999,0x900) && !registry.copy(0x100,0));
    std::weak_ptr<Attempt> retained=old;
    old.reset();registry.erase(0x300);require(!retained.expired());
    registry.erase(0x600);require(retained.expired());
    std::cout<<"PASS: late completion, callback/handle reuse, copy ownership, nested/unknown invocation, exception restoration and thread isolation. No native hook or SDK execution.\n";
    return 0;
 } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
