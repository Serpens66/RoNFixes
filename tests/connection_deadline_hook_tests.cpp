#include "fixes/multiplayer_connection_deadline/module.hpp"
#include "fixes/multiplayer_connection_deadline/deadline.hpp"
#include <Windows.h>
#include <array>
#include <cstring>
#include <stdexcept>
#include <cstdio>
#include "connected-timeout-fixture.hpp"
#include "connected-predicate-fixture.hpp"
#include "connected-return-fixture.hpp"
using namespace rf::multiplayer_connection_deadline;
static std::optional<rf::multiplayer_start_attempt::Context> synthetic_session(std::uintptr_t window) noexcept {
    return rf::multiplayer_start_attempt::Context{1,window,L"a"};
}
using Call=int(__thiscall*)(void*);
static Call poll_native;
static std::uint64_t tick, delay;
static unsigned checks;
static bool retire_on_entry;
static unsigned recoveries;
static bool recovery_observer(void* w,bool(*valid)(void*) noexcept){if(!valid(w))throw std::runtime_error("invalid recovery");++recoveries;return true;}
static void __cdecl entry_event(void* w){if(retire_on_entry)Attempt::retire_window(w);}
static void require(bool value){++checks;if(!value)throw std::runtime_error("hook assertion");}
static std::uint64_t clock_now(){return tick;}
static int __fastcall predicate_stub(void* payload,void*) {
    auto w=*static_cast<unsigned char**>(payload);
    int state;std::memcpy(&state,w+0x1f2c,4);
    return state==2?0:1;
}
static int __fastcall check_stub(void* window,void*) {
    tick+=delay;
    return poll_native(&window);
}
static void thunk(unsigned char* code,void* target) {
    // Exact audited five-byte entry; after its trampoline returns, unwind this
    // synthetic prologue and tail-call the stub. No original game body implied.
    const unsigned char body[]={0x55,0x8b,0xec,0x6a,0xff,0x83,0xc4,0x04,0x5d,0xb8,0,0,0,0,0xff,0xe0};
    std::memcpy(code,body,sizeof(body));std::memcpy(code+10,&target,4);
}
struct NativeString { unsigned char bytes[24]; };
static unsigned lookup_calls, local_calls, lookup_mode;
static unsigned char player[0x30];
static void* __fastcall assign_string(void* dst,void*,const void* src,unsigned offset,unsigned count) {
    require(offset==0 && count==0xffffffffu);
    std::memcpy(dst,src,24);return dst;
}
static void* __fastcall lookup_player(void*,void*,NativeString id) {
    ++lookup_calls;require(id.bytes[0]=='A' && id.bytes[16]==1 && id.bytes[20]==7);
    return lookup_mode ? player : nullptr;
}
static void __cdecl check_local() {++local_calls;}
static void jump(unsigned char* code,void* target) {
    code[0]=0xe9;
    auto delta=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(target)-reinterpret_cast<std::uintptr_t>(code+5));
    std::memcpy(code+1,&delta,4);
}
int main(){try{
    constexpr unsigned size=0xa40000;
    auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
    require(image!=nullptr);
    thunk(image+0x1bc9b0,reinterpret_cast<void*>(check_stub));
    thunk(image+0x61980,reinterpret_cast<void*>(predicate_stub));
    std::memcpy(image+0x67a30,callback_bytes,sizeof(callback_bytes));
    FlushInstructionCache(GetCurrentProcess(),image,size);
    const unsigned char modal_entry[]={0xc7,0x45,0xe4,0,0,0,0};
    std::memcpy(image+0x1bcb2b,modal_entry,7);
    auto spec=hooks(reinterpret_cast<std::uintptr_t>(image));rf::HookManager manager(image,size);
    // Recovery bodies are exercised by ready_slot_guard_tests. Here their exact
    // instruction prefixes provide synthetic installation/rollback boundaries.
    for(unsigned i=4;i<spec.size();++i)std::memcpy(image+spec[i].rva,spec[i].expected.data(),spec[i].expected.size());
    set_test_recovery_provider(recovery_observer);
    auto clean=[&]{
        require(manager.count()==0);
        for(auto& r:spec){require(!std::memcmp(image+r.rva,r.expected.data(),r.expected.size()));
            if(r.original_out)require(*r.original_out==nullptr);}
        require(!std::memcmp(image+0x67a30,callback_bytes,sizeof(callback_bytes)));
    };
    for(unsigned fail=0;fail<spec.size();++fail){
        bool rejected=false;try{manager.install_test_failure("deadline",spec,fail);}catch(const std::runtime_error&){rejected=true;}
        require(rejected);clean();
    }
    alignas(4) std::array<unsigned char,0x2000> window{};
    struct Callback{void* vtable;void* window;} captured{nullptr,window.data()};
    auto late=reinterpret_cast<void(__thiscall*)(void*)>(image+0x67a30);
    int state=1;std::memcpy(window.data()+0x1f2c,&state,4);
    late(&captured);std::memcpy(&state,window.data()+0x1f2c,4);require(state==2);
    set_test_clock(clock_now);
    set_test_session_provider(synthetic_session);
    poll_native=reinterpret_cast<Call>(image+0x61980);
    auto entry=reinterpret_cast<Call>(image+0x1bc9b0);
    for(unsigned cycle=0;cycle<2;++cycle){
        manager.install("deadline",spec);require(manager.count()==spec.size());
        for(auto elapsed:{29999ull,30000ull,30001ull}){
            state=1;std::memcpy(window.data()+0x1f2c,&state,4);tick=100;delay=elapsed;
            require(entry(window.data())==(elapsed>=30000?0:1));
            require(Attempt::poll(window.data(),tick)==Poll::outside_attempt);
        }
        late(reinterpret_cast<void*>(1));late(nullptr);
        state=1;std::memcpy(window.data()+0x1f2c,&state,4);late(&captured);
        std::memcpy(&state,window.data()+0x1f2c,4);require(state==1);
        manager.remove("deadline");clean();
        late(&captured);std::memcpy(&state,window.data()+0x1f2c,4);require(state==2);
    }
    // Original function frame and epilogue with a synthetic modal interior.
    // This verifies stack/SEH restoration through the installed mid-hook.
    std::memcpy(image+0x1bc9b0,frame_bytes,sizeof(frame_bytes));
    for(auto r:frame_relocs){std::uint32_t value;std::memcpy(&value,image+r,4);
        value+=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image)-0x400000);
        std::memcpy(image+r,&value,4);}
    std::memcpy(image+0x1bd005,epilogue_bytes,sizeof(epilogue_bytes));
    auto code=image+0x1bc9d7;
    // push ebx; call cdecl observer; add esp,4; mov eax,1; jmp modal return.
    const unsigned char interior[]={0x53,0xb8,0,0,0,0,0xff,0xd0,0x83,0xc4,4,0xb8,1,0,0,0};
    std::memcpy(code,interior,sizeof(interior));auto observer=reinterpret_cast<void*>(entry_event);
    std::memcpy(code+2,&observer,4);jump(code+sizeof(interior),image+0x1bcb2b);
    const unsigned char live_result[]={0xbe,1,0,0,0};
    std::memcpy(image+0x1bcb32,live_result,sizeof(live_result));jump(image+0x1bcb37,image+0x1bd005);
    FlushInstructionCache(GetCurrentProcess(),image,size);
    manager.install("deadline",spec);
    for(bool retired:{false,true})for(unsigned modal_result:{0u,1u}){
        std::memcpy(code+12,&modal_result,4);
        FlushInstructionCache(GetCurrentProcess(),code,sizeof(interior));
        retire_on_entry=retired;recoveries=0;
        // Neither the original frame nor the retired exit may dereference this.
        require(entry(reinterpret_cast<void*>(1))==(!retired && modal_result?1:0));
        require(recoveries==(!retired && !modal_result?1u:0u));
        require(Attempt::poll(reinterpret_cast<void*>(1),tick)==Poll::outside_attempt);
    }
    manager.remove("deadline");
    thunk(image+0x1bc9b0,reinterpret_cast<void*>(check_stub));
    std::printf("PASS original connection frame/epilogue: live and retired results through installed modal-return hook\n");
    // Execute the complete original modal predicate, keeping explicit adapters
    // only for string ownership, roster lookup and the local transport refresh.
    std::memcpy(image+0x61980,predicate_bytes,sizeof(predicate_bytes));
    for(auto r:predicate_relocs){
        std::uint32_t value;std::memcpy(&value,image+r,4);
        value+=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image)-0x400000);
        std::memcpy(image+r,&value,4);
    }
    jump(image+0x204c0,reinterpret_cast<void*>(assign_string));
    jump(image+0x1bd190,reinterpret_cast<void*>(check_local));
    unsigned char slots[8][0x3b]{};void* slot_ptr=slots;
    std::memcpy(image+0x80622c,&slot_ptr,4);
    void* vtable[37]{};vtable[36]=reinterpret_cast<void*>(lookup_player);
    void* sys=vtable;void* sys_ptr=&sys;std::memcpy(image+0xa335c8,&sys_ptr,4);
    FlushInstructionCache(GetCurrentProcess(),image,size);
    unsigned native_cases=0;
    for(bool patched:{false,true}){
        if(patched)manager.install("deadline",spec);
        for(unsigned selected=0;selected<8;++selected)for(bool skip:{false,true})
        for(unsigned mode=0;mode<3;++mode)for(int initial:{1,2})
        for(auto elapsed:{29999ull,30000ull,30001ull})for(unsigned joining:{0u,2u}){
            std::memset(slots,0,sizeof(slots));
            for(auto& slot:slots){slot[0]='A';slot[16]=1;slot[20]=7;slot[0x34]=1;}
            slots[selected][0x34]=skip?1:0;
            std::memset(player,0,sizeof(player));player[0x20]=static_cast<unsigned char>(joining);
            player[0x28]=mode==2?1:0;lookup_mode=mode;
            std::array<unsigned char,sizeof(slots)> before_slots{};
            std::array<unsigned char,sizeof(player)> before_player{};
            std::memcpy(before_slots.data(),slots,sizeof(slots));
            std::memcpy(before_player.data(),player,sizeof(player));
            std::memcpy(window.data()+0x1f2c,&initial,4);lookup_calls=local_calls=0;
            tick=100;delay=elapsed;
            const auto expected_state=patched && elapsed>=30000 && initial==1 ? 2 : initial;
            const bool incomplete=!skip && mode!=2;
            const auto expected_wait=incomplete && expected_state!=2 ? 1 : 0;
            require(entry(window.data())==expected_wait);
            std::memcpy(&state,window.data()+0x1f2c,4);require(state==expected_state);
            require(lookup_calls==(skip?0u:1u));require(local_calls==static_cast<unsigned>(expected_wait));
            require(!std::memcmp(before_slots.data(),slots,sizeof(slots)));
            require(!std::memcmp(before_player.data(),player,sizeof(player)));
            require(Attempt::poll(window.data(),tick)==Poll::outside_attempt);
            ++native_cases;
        }
        if(patched)manager.remove("deadline");
    }
    require(native_cases==1152);
    std::printf("PASS complete native connection predicate: %u cases, original and installed deadline hooks; string/lookup/local-refresh adapters; no game or native exception unwinding\n",native_cases);
    VirtualFree(image,0,MEM_RELEASE);
    std::printf("PASS installed deadline hooks: %u checks; 10 rollback positions, 2 install/remove cycles, original delayed callback restored\n",checks);
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
