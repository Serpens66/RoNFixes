#include "module.hpp"
#include "tracking.hpp"
#include "contract.hpp"
#include "fixes/multiplayer_close_guard/module.hpp"
#include "core/health.hpp"
#include <atomic>
#include <cstring>
#include <stdexcept>
#include <unordered_set>
namespace rf::multiplayer_rejoin_guard {
namespace {
std::uintptr_t base;
std::atomic<bool> health{true};
void* originals[8]{};
struct State {
    std::atomic<DWORD> owner{};
    std::unique_ptr<Tracking> tracking;
    std::unordered_set<std::uintptr_t> services;
};
State& state(){static auto* value=new State;return *value;}
bool on_thread(){
    auto& s=state();
    const auto current=GetCurrentThreadId();
    DWORD owner=0;
    // Claim ownership before allocating the registry. A competing callback
    // must return without inspecting tracking, even while allocation is pending.
    if(!s.owner.compare_exchange_strong(owner,current) && owner!=current){
        rf::latch_runtime_failure(health,"rejoin",__func__);
        return false;
    }
    if(!s.tracking)s.tracking=std::make_unique<Tracking>(current,base+0x9c0fc);
    return true;
}
void fail(const char* where) noexcept{rf::latch_runtime_failure(health,"rejoin",where);}
struct Invocation {
    std::shared_ptr<Ticket> ticket;Invocation* previous;
    static thread_local Invocation* active;
    explicit Invocation(std::shared_ptr<Ticket> t):ticket(std::move(t)),previous(active){active=this;}
    ~Invocation(){active=previous;}
};
thread_local Invocation* Invocation::active{};
std::shared_ptr<Ticket> lookup(void* p){return on_thread()?state().tracking->find(reinterpret_cast<std::uintptr_t>(p)):nullptr;}
void bind(std::uintptr_t callback,std::uintptr_t service,bool child){
    try{
        if(!on_thread())return;
        state().services.insert(service);
        auto active=Invocation::active;
        std::shared_ptr<Ticket> ticket;
        if(active){
            if(active->ticket->connection->service==service)ticket=state().tracking->child(callback,active->ticket);
        }else if(!child)ticket=state().tracking->root(callback,service);
        if(!ticket)fail(__func__);
    }catch(...){fail(__func__);}
}
void retry_capture(safetyhook::Context& c){bind(c.ebp-0x60,c.edi,false);}
void result_capture(safetyhook::Context& c){bind(c.esi,*reinterpret_cast<const std::uintptr_t*>(c.esi+4),true);}
void flush_capture(safetyhook::Context& c){bind(c.ebp-0x4c,c.edi,true);}
// The joined-network callback uses a distinct capture type but the same flush body.
void joined_flush_capture(safetyhook::Context& c){bind(c.ebp-0x1f0,c.edi,false);}
template<unsigned N> void* __fastcall copy(void* self,void*,void* storage){
    auto out=reinterpret_cast<void*(__thiscall*)(void*,void*)>(originals[N])(self,storage);
    try{if(!on_thread()||!state().tracking->copy(reinterpret_cast<std::uintptr_t>(out),reinterpret_cast<std::uintptr_t>(self)))fail(__func__);}catch(...){fail(__func__);}
    return out;
}
void dispose(std::uintptr_t callback) noexcept{
    try{if(!on_thread())return;auto vt=*reinterpret_cast<const std::uintptr_t*>(callback);
        if(vt==base+0x9b1a4||vt==base+0x9b4ec||vt==base+0x9b40c||vt==base+0x9b0e0)state().tracking->erase(callback);
    }catch(...){fail(__func__);}
}
void __fastcall result_delete(void* self,void*,unsigned deallocate){
    dispose(reinterpret_cast<std::uintptr_t>(self));
    reinterpret_cast<void(__thiscall*)(void*,unsigned)>(originals[6])(self,deallocate);
}
template<unsigned N> void __fastcall invoke(void* self,void*){
    std::shared_ptr<Ticket> ticket;
    try{ticket=lookup(N==4?static_cast<unsigned char*>(self)-4:self);if(!ticket){fail(__func__);return;}if(!ticket->enter())return;}catch(...){fail(__func__);return;}
    Invocation invocation(std::move(ticket));
    reinterpret_cast<void(__thiscall*)(void*)>(originals[N])(self);
}
void __fastcall result_invoke(void* self,void*,void* success,void* message){
    std::shared_ptr<Ticket> ticket;
    try{ticket=lookup(self);if(!ticket){fail(__func__);return;}if(!ticket->enter())return;}catch(...){fail(__func__);return;}
    Invocation invocation(std::move(ticket));
    reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(originals[5])(self,success,message);
}
void retire(std::uintptr_t service) noexcept{
    try{
        if(!on_thread())return;
        state().services.insert(service);
        if(!state().tracking->retire(service)){fail(__func__);return;}
        *reinterpret_cast<unsigned char*>(service+0x288)=0;
        reinterpret_cast<void(__thiscall*)(void*)>(base+0x20f80)(reinterpret_cast<void*>(service+0x28c));
    }catch(...){fail(__func__);}
}
void resetting(std::uintptr_t slot) noexcept{
    try{if(on_thread()&&state().services.contains(slot-0x208))retire(slot-0x208);}catch(...){fail(__func__);}
}
void closing(safetyhook::Context& c){retire(c.ecx);}
bool stale(){auto frame=Invocation::active;return frame&&!frame->ticket->current();}
void after_send(safetyhook::Context& c){if(stale())c.eip=base+0x1ebfd;}
void after_local_cleanup(safetyhook::Context& c){if(stale())c.eip=base+0x1ec55;}
}
bool healthy() noexcept{return health.load();}
void connect_shared_observers(bool enabled) noexcept {
    multiplayer_close_guard::set_connection_observers(enabled?multiplayer_close_guard::ConnectionObservers{resetting,dispose,retire}:multiplayer_close_guard::ConnectionObservers{});
}
std::vector<HookRequest> hooks_at(std::uintptr_t module){
    verify_contract(module);(void)state();base=module;
    std::vector<HookRequest> out;
    auto add=[&](const char* name,unsigned rva,void* fn,void** original=nullptr){out.push_back({name,rva,hook_bytes(rva),original?HookKind::inline_hook:HookKind::mid_hook,fn,original});};
    add("rejoin_retry_capture",0x1fbc1,reinterpret_cast<void*>(retry_capture));
    add("rejoin_result_capture",0x232f8,reinterpret_cast<void*>(result_capture));
    add("rejoin_flush_capture",0x1fcd4,reinterpret_cast<void*>(flush_capture));
    add("rejoin_retry_copy",0x23380,reinterpret_cast<void*>(copy<0>),&originals[0]);
    add("rejoin_flush_copy",0x23230,reinterpret_cast<void*>(copy<1>),&originals[1]);
    add("rejoin_result_copy",0x23440,reinterpret_cast<void*>(copy<2>),&originals[2]);
    add("rejoin_retry_invoke",0x23260,reinterpret_cast<void*>(invoke<3>),&originals[3]);
    // Hook the complete flush operator, avoiding the 8-byte forwarding thunk.
    add("rejoin_flush_invoke",0x1eac0,reinterpret_cast<void*>(invoke<4>),&originals[4]);
    add("rejoin_result_invoke",0x23420,reinterpret_cast<void*>(result_invoke),&originals[5]);
    add("rejoin_result_delete",0x233a0,reinterpret_cast<void*>(result_delete),&originals[6]);
    add("rejoin_close_retire",0x1e250,reinterpret_cast<void*>(closing));
    add("rejoin_flush_after_send",0x1eb7d,reinterpret_cast<void*>(after_send));
    add("rejoin_flush_after_cleanup",0x1ec43,reinterpret_cast<void*>(after_local_cleanup));
    add("rejoin_joined_flush_capture",0x1e7f9,reinterpret_cast<void*>(joined_flush_capture));
    add("rejoin_joined_flush_copy",0x235c0,reinterpret_cast<void*>(copy<7>),&originals[7]);
    return out;
}
}
