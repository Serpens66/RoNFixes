#include "fixes/multiplayer_update_completion/callback_bindings.hpp"
#include <iostream>
using namespace rf::multiplayer_update_completion;
using Status=CallbackBindings::Status;
void check(bool value){if(!value)throw std::runtime_error("update callback bindings");}
int main(){try{
    unsigned cases=0;CallbackBindings map;auto old=std::make_shared<Epoch>();
    check(map.capture(10,100,old,2)&&map.copy(10,11)&&map.copy(11,12));
    auto retained=map.inspect(12).ticket;
    map.destroyed(10);map.destroyed(11);
    check(retained && retained->proxy==100 && retained->expected==2);
    old->invalidate();auto current=std::make_shared<Epoch>();
    check(map.capture(10,100,current,2));
    check(map.inspect(12).status==Status::stale && map.inspect(10).status==Status::accepted);++cases;
    // Old destruction must not erase a new request at another reused root address.
    map.destroyed(12);check(map.inspect(10).status==Status::accepted);++cases;
    check(map.copy(10,20));auto claimed=map.claim(20);
    check(claimed.status==Status::accepted && claimed.ticket->epoch==current);
    check(map.claim(10).status==Status::duplicate);
    check(map.copy(20,21)&&map.claim(21).status==Status::duplicate);++cases;
    check(!map.copy(99,30)&&!map.copy(10,21)&&!map.capture(10,100,current,3));
    check(map.inspect(99).status==Status::unknown);++cases;
    map.destroyed(20);check(claimed.ticket->completion_seen);
    check(map.capture(20,200,current,3));
    auto next=map.claim(20);check(next.status==Status::accepted && next.ticket!=claimed.ticket);
    check(claimed.ticket->proxy==100 && next.ticket->proxy==200);++cases;
    bool rejected=false;
    std::thread other([&]{try{map.inspect(10);}catch(const std::logic_error&){rejected=true;}});
    other.join();check(rejected);++cases;
    std::cout<<"PASS "<<cases<<" callback identity sequences: copy chains, address reuse, stale/duplicate, retained claim, foreign thread.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
