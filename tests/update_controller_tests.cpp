#include "fixes/multiplayer_update_completion/controller.hpp"
#include <iostream>
using namespace rf::multiplayer_update_completion;
unsigned live;
void check(bool b){if(!b)throw std::runtime_error("update controller");}
void* __fastcall copy(void* source,void*,void*){++live;return new unsigned(*static_cast<unsigned*>(source));}
void __fastcall destroy(void* p,void*,unsigned release){if(release!=1)std::terminate();--live;delete static_cast<unsigned*>(p);}
CallbackOwner retained(){unsigned source=7;return CallbackOwner(&source,reinterpret_cast<CallbackOwner::Copy>(copy),reinterpret_cast<CallbackOwner::Destroy>(destroy));}
constexpr auto timeout=static_cast<std::int32_t>(0x80040201u);
void setup(Controller& c){c.constructed(100);auto a=c.begin(100);c.increment(100,1);check(c.returned(100,a,0,200));c.increment(100,2);}
int main(){try{
    unsigned cases=0;
    {
        Controller c;setup(c);check(c.capture(10,100,2)&&c.copy(10,11));c.destroyed_callback(10);
        auto accepted=c.complete(11,0x40200,0,{200,1,1},100,timeout,retained());
        check(accepted.status==CallbackBindings::Status::accepted&&!accepted.ready&&live==1);
        check(c.inspect(11).status==CallbackBindings::Status::duplicate);
        auto batch=c.pending(100);check(batch.tokens().size()==1);
        check(c.needs_snapshot(batch,batch.tokens()[0]));
        auto ready=c.poll(batch,batch.tokens()[0],{200,2,2});
        check(ready&&ready->decision.action==Action::deliver&&ready->decision.result==0);
        check(!c.poll(batch,batch.tokens()[0],{200,2,3}));++cases;
        check(!c.needs_snapshot(batch,batch.tokens()[0]));
    }
    check(live==0);
    {
        Controller c;setup(c);check(c.capture(10,100,2));
        auto ready=c.complete(10,0x40200,timeout,{200,std::nullopt,1},100,timeout,retained());
        check(ready.ready&&ready.ready->decision.result==timeout);++cases;
    }
    check(live==0);
    {
        Controller c;setup(c);check(c.capture(10,100,2));
        c.complete(10,0x40200,0,{200,1,1},100,timeout,retained());
        auto clear=c.clearing(100,200,200);check(clear.has_value());c.cleared(*clear,0);
        auto next=c.begin(100);c.increment(100,1);check(c.returned(100,next,0,200));
        auto batch=c.pending(100);auto stale=c.poll(batch,batch.tokens()[0],{200,1,2});
        check(stale&&stale->decision.action==Action::discard);++cases;
    }
    check(live==0);
    {
        Controller c;setup(c);check(c.capture(10,100,2));
        c.complete(10,0x40200,0,{200,1,1},100,timeout,retained());
        auto old_batch=c.pending(100);auto old_token=old_batch.tokens()[0];
        c.destructed(100);c.destroyed_callback(10);setup(c);check(c.capture(10,100,2));
        c.complete(10,0x40200,0,{200,1,1},100,timeout,retained());
        auto new_batch=c.pending(100);check(new_batch.tokens()[0]==old_token);
        check(!c.poll(old_batch,old_token,{200,2,2}));
        check(!c.needs_snapshot(old_batch,old_token));
        check(c.pending(100).tokens().size()==1);
        auto ready=c.poll(new_batch,old_token,{200,2,2});check(ready&&ready->decision.action==Action::deliver);++cases;
    }
    check(live==0);
    {
        Controller c;setup(c);check(c.capture(10,100,2));c.retire(100);
        auto stale=c.complete(10,timeout,std::nullopt,{0,std::nullopt,1},100,timeout,retained());
        check(stale.status==CallbackBindings::Status::stale&&!stale.ready&&live==0);++cases;
    }
    {
        Controller c;setup(c);check(c.capture(10,100,2));
        c.complete(10,0x40200,0,{200,1,1},100,timeout,retained());
        auto batch=c.pending(100);auto expired=c.poll(batch,batch.tokens()[0],{200,std::nullopt,100});
        check(expired&&expired->decision.result==timeout);++cases;
    }
    check(live==0);
    {
        Controller c;setup(c);check(c.capture(10,100,2));
        c.complete(10,0x40200,0,{200,1,1},100,timeout,retained());
        auto batch=c.pending(100);
        c.begin(100); // New creation is in progress; there is no new handle yet.
        check(!c.needs_snapshot(batch,batch.tokens()[0]));
        auto stale=c.poll(batch,batch.tokens()[0],{0,std::nullopt,2});
        check(stale&&stale->decision.action==Action::discard);++cases;
    }
    check(live==0);
    std::cout<<"PASS "<<cases<<" integrated controller sequences: delayed success, SDK error, clear/recreate, instance+token reuse, stale completion, expiry, unbound replacement. Native access and receiver invocation excluded.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
