#include "fixes/multiplayer_rejoin_guard/module.hpp"
#include "hooks/manager.hpp"
#include "fixes/multiplayer_close_guard/module.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <source_location>
#include <chrono>
#include <cstdlib>
#include <new>
#include <semaphore>
#include <string_view>
#include <thread>
#include "rejoin_fixture.hpp"
namespace {
thread_local bool pause_next_allocation;
std::binary_semaphore allocation_entered{0};
std::binary_semaphore allocation_may_finish{0};
}
void* operator new(std::size_t count) {
    if(pause_next_allocation){
        pause_next_allocation=false;
        allocation_entered.release();
        if(!allocation_may_finish.try_acquire_for(std::chrono::seconds(5)))throw std::bad_alloc();
    }
    if(auto* memory=std::malloc(count?count:1))return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept {std::free(memory);}
void operator delete(void* memory,std::size_t) noexcept {std::free(memory);}
void require(bool value,const std::source_location where=std::source_location::current()){if(!value)throw std::runtime_error("rejoin hook contract at line "+std::to_string(where.line()));}
unsigned descriptor_calls,join_calls,allocated,released;
void put(unsigned char* p,unsigned offset,unsigned value){std::memcpy(p+offset,&value,4);}
unsigned get(const unsigned char* p,unsigned offset){unsigned value;std::memcpy(&value,p+offset,4);return value;}
void jump(unsigned char* p,void* target){p[0]=0xe9;put(p,1,static_cast<unsigned>(static_cast<unsigned char*>(target)-(p+5)));}
struct Client{unsigned* table;unsigned char descriptor[24];};
void* __fastcall descriptor(Client* c,void*){++descriptor_calls;return c->descriptor;}
void run_flush_case();bool exercise_flush;
void* retained_results[2]{};bool retain_results;unsigned native_base,leaves,resets;
void __fastcall join(Client*,void*,void*,unsigned char* callback){
    ++join_calls;
    if(exercise_flush)run_flush_case();
    if(retain_results){auto copy=reinterpret_cast<void*(__thiscall*)(void*,void*)>(native_base+0x23440);for(auto& result:retained_results)result=copy(reinterpret_cast<void*>(get(callback,36)),nullptr);}
}
void __fastcall leave(Client*,void*,void*){++leaves;}
void __fastcall reset_callbacks(Client*,void*){++resets;}
void __fastcall no_op(void*,void*){}
void __fastcall destroy_local(void*,void*,bool deallocate){require(!deallocate);}
void* __fastcall copy_string(void* out,void*,const void* in){std::memcpy(out,in,24);return out;}
void* __cdecl allocate(unsigned size){++allocated;return HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,size);}
void __cdecl release(void* p,unsigned){require(HeapFree(GetProcessHeap(),0,p)!=0);++released;}
void prepare_capture(const std::vector<rf::HookRequest>& hooks,unsigned char* capture,unsigned char* service){
    safetyhook::Context c{};c.ebp=reinterpret_cast<unsigned>(capture)+0x60;c.edi=reinterpret_cast<unsigned>(service);
    for(const auto& h:hooks)if(h.name=="rejoin_retry_capture")reinterpret_cast<safetyhook::MidHookFn>(h.destination)(c);
}
void retire_capture(const std::vector<rf::HookRequest>& hooks,unsigned char* service){
    safetyhook::Context c{};c.ecx=reinterpret_cast<unsigned>(service);
    for(const auto& h:hooks)if(h.name=="rejoin_close_retire")reinterpret_cast<safetyhook::MidHookFn>(h.destination)(c);
}
const std::vector<rf::HookRequest>* active_hooks;unsigned char* active_service;unsigned* active_control;Client* active_client;unsigned sends;bool reenter_send=true;unsigned dtos,players;
void cache_packet(const char* payload){
    auto map=static_cast<unsigned*>(allocate(32));auto vector=static_cast<unsigned*>(allocate(12));auto data=static_cast<unsigned char*>(allocate(3));std::memcpy(data,payload,3);
    vector[0]=reinterpret_cast<unsigned>(data);vector[1]=vector[2]=reinterpret_cast<unsigned>(data+3);map[0]=reinterpret_cast<unsigned>(vector);
    put(active_service,0x290,reinterpret_cast<unsigned>(map));put(active_service,0x294,8);put(active_service,0x298,0);put(active_service,0x29c,1);
}
void __fastcall buy_vector(unsigned* vector,void*,unsigned size){auto data=static_cast<unsigned char*>(allocate(size));vector[0]=vector[1]=reinterpret_cast<unsigned>(data);vector[2]=reinterpret_cast<unsigned>(data+size);}
void __fastcall send_reentrant(Client*,void*,unsigned size,const void* bytes){
    require(size==3&&!std::memcmp(bytes,"abc",3));++sends;if(!reenter_send)return;active_control[1]=2;
    reinterpret_cast<void(__thiscall*)(void*)>(native_base+0x20390)(active_service+0x208);
    require(get(active_service,0x208)==0&&get(active_service,0x29c)==0);
    put(active_service,0x208,reinterpret_cast<unsigned>(active_client));put(active_service,0x20c,reinterpret_cast<unsigned>(active_control));
    cache_packet("xyz");
}
void run_flush_case(){
    unsigned char capture[40]{},copy[40]{};put(capture,0,native_base+0x9b4ec);put(capture,4,reinterpret_cast<unsigned>(active_service));
    safetyhook::Context c{};c.ebp=reinterpret_cast<unsigned>(capture)+0x4c;c.edi=reinterpret_cast<unsigned>(active_service);
    for(const auto& h:*active_hooks)if(h.name=="rejoin_flush_capture")reinterpret_cast<safetyhook::MidHookFn>(h.destination)(c);
    reinterpret_cast<void*(__thiscall*)(void*,void*)>(native_base+0x23230)(capture,copy);
    cache_packet("abc");reinterpret_cast<void(__thiscall*)(void*)>(native_base+0x1eac0)(copy+4);
    require(sends==1&&get(active_service,0x29c)==1);
    auto map=reinterpret_cast<unsigned*>(get(active_service,0x290));auto vector=reinterpret_cast<unsigned*>(map[0]);require(!std::memcmp(reinterpret_cast<void*>(vector[0]),"xyz",3));
    // The replacement queue is still owned by the new state, not consumed by old flush.
    retire_capture(*active_hooks,active_service);
    auto dispose=reinterpret_cast<void(__thiscall*)(void*,bool)>(native_base+0x22ff0);dispose(capture,false);dispose(copy,false);
}
unsigned long long* __cdecl clock_now(unsigned long long* out){static unsigned long long tick=1000;*out=++tick;return out;}
void __cdecl push_single(unsigned char* begin,unsigned char* end,unsigned){require(end-begin==56);}
void __cdecl pop_single(){}
void* __fastcall dto(void* self,void*){++dtos;return self;}
void* __fastcall make_player(unsigned* out,void*){++players;out[0]=out[1]=0;return out;}
int __stdcall membership(void*,unsigned* out){*out=1;return 0;}
bool __fastcall countdown(void*,void*){return false;}
void first_owner() {
    constexpr unsigned size=0xc0000;
    auto* image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));
    require(image!=nullptr);
    load_rejoin_fixture(image);
    const auto base=reinterpret_cast<unsigned>(image);
    const auto hooks=rf::multiplayer_rejoin_guard::hooks_at(base);
    struct Capture {
        alignas(4) unsigned char service[0x940]{};
        alignas(4) unsigned char storage[40]{};
        unsigned client{};
        unsigned control[4]{};
        explicit Capture(unsigned base) {
            control[0]=base+0x9c0fc;
            control[1]=control[2]=1;
            control[3]=reinterpret_cast<unsigned>(&client);
            put(service,0x208,control[3]);
            put(service,0x20c,reinterpret_cast<unsigned>(control));
            put(storage,0,base+0x9b1a4);
            put(storage,4,reinterpret_cast<unsigned>(service));
        }
    } first(base), contender(base);
    std::jthread initializing([&]{
        // hooks_at already allocated the shared State. Stop inside the first
        // Tracking allocation, while the callback is acquiring ownership.
        pause_next_allocation=true;
        prepare_capture(hooks,first.storage,first.service);
    });
    const bool entered=allocation_entered.try_acquire_for(std::chrono::seconds(5));
    if(entered){
        std::jthread competing([&]{prepare_capture(hooks,contender.storage,contender.service);});
        competing.join();
    }
    const auto contender_weak_count=contender.control[2];
    allocation_may_finish.release();
    initializing.join();
    require(entered && contender_weak_count==1 && first.control[2]==2);
    require(!rf::multiplayer_rejoin_guard::healthy()); // Rejected foreign thread is reported.
    std::cout<<"PASS first callback owns tracking throughout allocation; foreign callback does not pin a client\n";
}
int main(int argc,char** argv){try{
    if(argc==2 && std::string_view(argv[1])=="first_owner"){first_owner();return 0;}
    require(argc==1);
    constexpr unsigned size=0xc0000;
    auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
    load_rejoin_fixture(image);auto base=reinterpret_cast<std::uintptr_t>(image);
    auto original=std::vector<unsigned char>(image,image+size);
    auto hooks=rf::multiplayer_rejoin_guard::hooks_at(base);require(hooks.size()==15);
    unsigned corruptions=0;
    for(auto [rva,length]:guarded_ranges())for(unsigned offset=0;offset<length;++offset){
        image[rva+offset]^=1;bool rejected=false;
        try{(void)rf::multiplayer_rejoin_guard::hooks_at(base);}catch(const std::runtime_error&){rejected=true;}
        image[rva+offset]^=1;require(rejected);++corruptions;
    }
    rf::HookManager manager(image,size);manager.validate(hooks);
    unsigned rollbacks=0;
    for(unsigned boundary=0;boundary<hooks.size();++boundary){
        bool rejected=false;
        try{manager.install_test_failure("rejoin",hooks,boundary);}catch(const std::runtime_error& e){
            require(std::string(e.what())=="Injected activation failure (test)");rejected=true;
        }
        require(rejected&&manager.count()==0&&!memcmp(image,original.data(),size));
        for(const auto& h:hooks)if(h.original_out)require(*h.original_out==nullptr);
        ++rollbacks;
    }
    manager.install("rejoin",hooks);require(manager.count()==15);
    for(const auto& h:hooks){require(image[h.rva]==0xe9);if(h.original_out)require(*h.original_out!=nullptr);}
    manager.remove("rejoin");require(manager.count()==0&&!memcmp(image,original.data(),size));
    manager.install("rejoin",hooks);manager.remove("rejoin");require(!memcmp(image,original.data(),size));
    // ABI adapters are outside guarded bodies. Capture/close entry contexts are
    // supplied explicitly; the copy/invoke/result-capture/delete hooks run natively.
    jump(image+0x7330,reinterpret_cast<void*>(copy_string));jump(image+0x86496,reinterpret_cast<void*>(allocate));
    jump(image+0x864c6,reinterpret_cast<void*>(release));image[0x86488]=0xc3;
    put(image,0x9b0f0,base+0x233a0);native_base=base;
    jump(image+0x22490,reinterpret_cast<void*>(buy_vector));jump(image+0x878cf,reinterpret_cast<void*>(memmove));
    put(image,0x9b4ec,base+0x23230);put(image,0x9b4f0,base+0x23230);put(image,0x9b4f4,base+0x23220);put(image,0x9b4fc,base+0x22ff0);
    put(image,0x9b40c,base+0x235c0);put(image,0x9b410,base+0x235c0);put(image,0x9b414,base+0x23220);put(image,0x9b41c,base+0x22ff0);
    jump(image+0x129c0,reinterpret_cast<void*>(clock_now));jump(image+0x21c20,reinterpret_cast<void*>(push_single));jump(image+0x22ae0,reinterpret_cast<void*>(pop_single));
    jump(image+0x4050,reinterpret_cast<void*>(dto));jump(image+0x217b0,reinterpret_cast<void*>(make_player));jump(image+0x4f10,reinterpret_cast<void*>(countdown));put(image,0x981fc,reinterpret_cast<unsigned>(membership));
    put(image,0x9b0b8,reinterpret_cast<unsigned>(destroy_local));
    jump(image+0x2be30,reinterpret_cast<void*>(no_op));jump(image+0x44bc0,reinterpret_cast<void*>(no_op));jump(image+0x71f0,reinterpret_cast<void*>(copy_string));
    auto shared_all=rf::multiplayer_close_guard::hooks_at(base);std::vector<rf::HookRequest> shared;
    for(auto& h:shared_all)if(h.name=="close_delete"||h.name=="close_reset"||h.name=="close_session_stop")shared.push_back(h);
    require(shared.size()==3);manager.install("shared",shared);rf::multiplayer_rejoin_guard::connect_shared_observers(true);
    unsigned table[15]{0,reinterpret_cast<unsigned>(descriptor),0,reinterpret_cast<unsigned>(join),reinterpret_cast<unsigned>(leave)};table[14]=reinterpret_cast<unsigned>(reset_callbacks);table[6]=reinterpret_cast<unsigned>(send_reentrant);
    Client client{table,{}};put(client.descriptor,20,15);
    unsigned control[4]{base+0x9c0fc,1,1,reinterpret_cast<unsigned>(&client)};
    unsigned char service[0x940]{},source[40]{},copied[40]{};
    put(service,0x208,reinterpret_cast<unsigned>(&client));put(service,0x20c,reinterpret_cast<unsigned>(control));
    put(source,0,base+0x9b1a4);put(source,4,reinterpret_cast<unsigned>(service));
    manager.install("rejoin",hooks);
    prepare_capture(hooks,source,service);
    auto copy_task=reinterpret_cast<void*(__thiscall*)(void*,void*)>(image+0x23380);
    auto invoke_task=reinterpret_cast<void(__thiscall*)(void*)>(image+0x23260);
    require(copy_task(source,copied)==copied);
    invoke_task(copied);require(descriptor_calls==1&&join_calls==1&&allocated==1&&released==1);
    invoke_task(source);require(join_calls==1); // Same logical one-shot invocation.
    prepare_capture(hooks,source,service);require(copy_task(source,copied)==copied);
    retire_capture(hooks,service); // Retains the exact client address deliberately.
    invoke_task(copied);require(join_calls==1);
    prepare_capture(hooks,source,service);invoke_task(source);require(join_calls==2&&allocated==released);
    retire_capture(hooks,service);require(rf::multiplayer_rejoin_guard::healthy());
    prepare_capture(hooks,source,service);retain_results=true;invoke_task(source);retain_results=false;
    require(retained_results[0]&&retained_results[1]&&allocated==released+2);
    control[1]=2;auto native_reset=reinterpret_cast<void(__thiscall*)(void*)>(image+0x20390);
    native_reset(service+0x208);require(get(service,0x208)==0&&get(service,0x20c)==0&&control[1]==1&&leaves==1&&resets==1);
    // Reuse exactly the same live client: old success/failure must stay obsolete.
    put(service,0x208,reinterpret_cast<unsigned>(&client));put(service,0x20c,reinterpret_cast<unsigned>(control));service[0x288]=1;
    auto invoke_result=reinterpret_cast<void(__thiscall*)(void*,bool*,void*)>(image+0x23420);
    auto delete_result=reinterpret_cast<void(__thiscall*)(void*,bool)>(image+0x233a0);
    for(unsigned i=0;i<2;++i){bool success=i!=0;invoke_result(retained_results[i],&success,nullptr);require(service[0x288]==1);delete_result(retained_results[i],true);retained_results[i]=nullptr;}
    require(allocated==released&&rf::multiplayer_rejoin_guard::healthy());
    active_hooks=&hooks;active_service=service;active_control=control;active_client=&client;
    prepare_capture(hooks,source,service);exercise_flush=true;invoke_task(source);exercise_flush=false;
    require(sends==1&&allocated==released&&rf::multiplayer_rejoin_guard::healthy());
    // Current success executes the full result body and its native scheduler chain.
    unsigned char scheduled[56]{};put(service,0x8c8,reinterpret_cast<unsigned>(scheduled));put(service,0x8cc,reinterpret_cast<unsigned>(scheduled));put(service,0x8d0,reinterpret_cast<unsigned>(scheduled+56));
    put(service,0x734,1);service[0x288]=1;prepare_capture(hooks,source,service);retain_results=true;invoke_task(source);retain_results=false;
    bool success=true;invoke_result(retained_results[0],&success,nullptr);
    require(service[0x288]==0&&dtos==1&&players==1&&get(service,0x8cc)==reinterpret_cast<unsigned>(scheduled+56));
    invoke_result(retained_results[1],&success,nullptr);require(dtos==1&&players==1);
    cache_packet("abc");reenter_send=false;
    reinterpret_cast<void(__thiscall*)(void*)>(image+0x12fc0)(service+0x8c8);reenter_send=true;
    require(sends==2&&get(service,0x29c)==0&&get(service,0x8cc)==get(service,0x8c8));
    for(auto& result:retained_results){delete_result(result,true);result=nullptr;}
    retire_capture(hooks,service);require(allocated==released&&rf::multiplayer_rejoin_guard::healthy());

    // Native alternate producer: locked game, no countdown, no Rejoin invocation.
    auto joined=reinterpret_cast<void(__thiscall*)(void*,void*,void*)>(image+0x1e760);
    put(service,0x734,1);joined(service,nullptr,nullptr);
    require(get(service,0x8cc)==reinterpret_cast<unsigned>(scheduled+56));
    cache_packet("abc");reenter_send=false;
    reinterpret_cast<void(__thiscall*)(void*)>(image+0x12fc0)(service+0x8c8);
    require(sends==3&&get(service,0x29c)==0&&rf::multiplayer_rejoin_guard::healthy());
    retire_capture(hooks,service);require(allocated==released);
    joined(service,nullptr,nullptr);retire_capture(hooks,service);
    cache_packet("xyz"); // Same client address; old queued flush must not consume the new cache.
    reinterpret_cast<void(__thiscall*)(void*)>(image+0x12fc0)(service+0x8c8);
    require(sends==3&&get(service,0x29c)==1&&rf::multiplayer_rejoin_guard::healthy());
    retire_capture(hooks,service);reenter_send=true;
    std::cout<<"PASS alternate joined-network capture -> native Schedule/Copy/Move/Update/Flush, current send preserved and retired same-client task suppressed.\n";

    prepare_capture(hooks,source,service);copy_task(source,copied);cache_packet("abc");
    control[1]=2;put(service,0x734,0);put(service,0x930,1);service[0x288]=1;
    reinterpret_cast<void(__thiscall*)(void*)>(image+0x14d60)(service);
    require(get(service,0x930)==0&&get(service,0x208)==0&&get(service,0x20c)==0&&get(service,0x29c)==0&&service[0x288]==0&&control[1]==1);
    put(service,0x208,reinterpret_cast<unsigned>(&client));put(service,0x20c,reinterpret_cast<unsigned>(control));
    auto before_stop_retry=join_calls;invoke_task(copied);require(join_calls==before_stop_retry);
    prepare_capture(hooks,source,service);invoke_task(source);require(join_calls==before_stop_retry+1);retire_capture(hooks,service);
    require(allocated==released&&rf::multiplayer_rejoin_guard::healthy());
    auto delete_small=reinterpret_cast<void(__thiscall*)(void*,bool)>(image+0x22ff0);delete_small(source,false);delete_small(copied,false);
    require(control[2]==1);rf::multiplayer_rejoin_guard::connect_shared_observers(false);
    manager.remove("rejoin");manager.remove("shared");
    for(auto [rva,length]:guarded_ranges())require(!memcmp(image+rva,original.data()+rva,length));
    VirtualFree(image,0,MEM_RELEASE);
    std::cout<<"PASS current success -> native Schedule/Copy/Move -> Update/Flush: reconnect flag cleared, one completion despite copies, cached payload sent, task/cache removed and captures released. Single-task heap/clock/DTO/player/SDK adapters.\n";
    std::cout<<"PASS installed flush hooks with native Reset/Tidy during send: old queue cleared, local copy freed, replacement queue untouched, shared capture disposal balanced. Flush capture entry and send callback are explicit reentrancy adapters.\n";
    std::cout<<"PASS shared native Reset/Delete observers and copied late false/true results: old generation suppressed despite identical client reuse; native result frees balanced, all weak pins released, hooks restored.\n";
    std::cout<<"PASS installed native retry Copy/Invoke/result-capture/Delete: current callback executes, duplicate copy suppressed, retired same-client callback suppressed, new generation executes. Capture/retire entry contexts and network/string/heap helpers are adapters.\n";

    std::cout<<"PASS "<<corruptions<<" full-function byte corruptions rejected; "<<rollbacks<<" activation boundaries rolled back; 15 native hooks installed twice and all original bytes restored. Installation checks completed before separate callback execution.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
