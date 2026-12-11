#include "fixes/multiplayer_connection_deadline/deadline.hpp"
#include <thread>
#include <stdexcept>
#include <limits>
#include <cstdio>
using namespace rf::multiplayer_connection_deadline;
static unsigned checks;
static void require(bool value) { ++checks; if(!value) throw std::runtime_error("deadline assertion"); }
int main() {
    int a{}, b{};
    require(Attempt::poll(&a,0)==Poll::outside_attempt);
    {
        Attempt outer(&a,100);
        require(Attempt::poll(&a,100)==Poll::waiting);
        require(Attempt::poll(&a,30099)==Poll::waiting);
        require(Attempt::poll(&a,30100)==Poll::expired);
        require(Attempt::poll(&b,30100)==Poll::outside_attempt);
        require(Attempt::poll(nullptr,30100)==Poll::outside_attempt);
        bool isolated=false;
        std::thread worker([&]{
            isolated=Attempt::poll(&a,30100)==Poll::outside_attempt;
            Attempt other(&a,40000);
            isolated=isolated && Attempt::poll(&a,40001)==Poll::waiting;
        });
        worker.join();require(isolated);
        try {
            Attempt inner(&b,20000);
            require(Attempt::poll(&a,30100)==Poll::outside_attempt);
            require(Attempt::poll(&b,30100)==Poll::waiting);
            throw 17;
        } catch(int) {}
        require(Attempt::poll(&a,30100)==Poll::expired);
        { Attempt sameAddress(&a,40000);require(Attempt::poll(&a,40001)==Poll::waiting); }
        require(Attempt::poll(&a,40001)==Poll::expired);
    }
    require(Attempt::poll(&a,90000)==Poll::outside_attempt);
    { Attempt next(&a,90000);require(Attempt::poll(&a,90001)==Poll::waiting); }
    {
        Attempt outer(&a,0);outer.bind_session(1,L"old");
        {
            Attempt inner(&b,1);inner.bind_session(1,L"new");
            Attempt::retire_lobby(1,L"old");
            require(outer.retired() && !inner.retired());
            Attempt::retire_lobby(2,L"new");require(!inner.retired());
            Attempt::retire_lobby(1,L"");require(!inner.retired());
            Attempt::retire_service(0);require(!inner.retired());
            Attempt::retire_window(nullptr);require(!inner.retired());
            // A completed old interval cannot retire a later same-address scope.
            {Attempt reused(&a,2);reused.bind_session(2,L"old");require(!reused.retired());
             Attempt::retire_service(1);require(inner.retired() && !reused.retired());}
        }
        require(outer.retired());
    }
    {
        Attempt outer(&a,0);outer.bind_session(1,L"lobby");
        try {
            Attempt inner(&a,1);inner.bind_session(1,L"lobby");
            Attempt::retire_window(&a);require(outer.retired() && inner.retired());
            throw 19;
        }catch(int){}
        require(outer.retired());
    }
    {
        Attempt next(&a,0);next.bind_session(1,L"lobby");require(!next.retired());
        bool rejected=false;
        try{next.bind_session(2,L"replacement");}catch(const std::logic_error&){rejected=true;}
        require(rejected);Attempt::retire_lobby(1,L"lobby");require(next.retired());
    }
    {
        Attempt unbound(&a,0);
        Attempt::retire_service(1);Attempt::retire_lobby(1,L"lobby");require(!unbound.retired());
        bool rejected=false;
        try{unbound.bind_session(0,L"lobby");}catch(const std::logic_error&){rejected=true;}
        require(rejected);Attempt::retire_window(&a);require(unbound.retired());
    }
    {
        Attempt outer(&a,0);Attempt::interrupt_current(&b);require(!outer.interrupted());
        {Attempt inner(&b,0);Attempt::interrupt_current(&a);require(!outer.interrupted());
         Attempt::interrupt_current(&b);require(inner.interrupted());}
        require(!outer.interrupted());Attempt::interrupt_current(&a);require(outer.interrupted());
    }
    {Attempt retired(&a,0);Attempt::retire_window(&a);Attempt::interrupt_current(&a);require(!retired.interrupted());}
    // Unsigned subtraction preserves elapsed time across counter wrap.
    constexpr auto start=std::numeric_limits<std::uint64_t>::max()-999;
    { Attempt wrap(&a,start);
      require(Attempt::poll(&a,start+29999)==Poll::waiting);
      require(Attempt::poll(&a,start+30000)==Poll::expired); }
    require(Attempt::poll(&a,0)==Poll::outside_attempt);
    std::printf("PASS connection deadline: %u checks; boundaries, nesting, unwind, reuse, thread isolation, nested session retirement\n",checks);
}
