#include <windows.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <vector>
#include "capacity_fixture.hpp"
#include "fixes/multiplayer_capacity/module.hpp"
#include "core/config.hpp"

static unsigned char* image;
static void* cleanup;
static unsigned modes[3], releases[3], closes;
static void* owned[3];
static unsigned char* active_frame;
static unsigned string_mode;
static unsigned sys[11],before[11],allocations;
static void* guard_entry;
static unsigned guts[4], pool_slots[2];
static wchar_t characters[9];
static void check(bool ok, unsigned line) { if(!ok) { std::fprintf(stderr,"Failed check at line %u\n",line); ExitProcess(91); } }
#define require(ok) check((ok),__LINE__)
static unsigned& word(void* p) { return *static_cast<unsigned*>(p); }

// This adapter owns synthetic allocations, not memory belonging to the game.
static void __cdecl release_adapter(void* p) {
    unsigned found=3;
    for(unsigned i=0;i<3;++i) if(owned[i]==p) found=i;
    require(found<3 && releases[found]++==0);
    std::free(p);
}
static void __cdecl invalid_adapter() { require(false); }
static void __fastcall close_adapter(void* p, void*) {
    require(p==active_frame-0xc4 && word(active_frame-4)==0xffffffff);
    ++closes;
    using Close=void(__thiscall*)(void*);
    reinterpret_cast<Close>(image+0x35a0)(p);
    require(word(p)==0);
    require(word(image+0x11cd68)==(string_mode>=3 ? 1u : 0u));
    require(word(image+0x120e98+56+4)==(string_mode==3 ? 1u : 0u));
    if(string_mode>=3) require(pool_slots[0]==reinterpret_cast<unsigned>(guts));
    if(string_mode==3) require(pool_slots[1]==reinterpret_cast<unsigned>(characters));
    if(string_mode==2) require((guts[3]&0xffff)==1);
}
static void __cdecl prepare_frame(unsigned char* f) {
    active_frame=f;
    word(f-0x2c)=reinterpret_cast<unsigned>(sys);
    const unsigned offsets[]={0x98,0xb0,0x44};
    for(unsigned i=0;i<3;++i) {
        auto s=f-offsets[i];
        std::memset(s,0,24);
        owned[i]=nullptr;
        word(s+20)=7;
        if(modes[i]) {
            const unsigned capacity=modes[i]==1 ? 15 : 2055;
            owned[i]=std::malloc((capacity+1)*2+64);
            require(owned[i]!=nullptr);
            auto data=reinterpret_cast<std::uintptr_t>(owned[i]);
            if(modes[i]==2) {
                data=(data+4+31)&~std::uintptr_t(31);
                word(reinterpret_cast<void*>(data-4))=reinterpret_cast<unsigned>(owned[i]);
            }
            word(s)=static_cast<unsigned>(data);
            word(s+20)=capacity;
        }
    }
    std::memset(f-0xc4,0,20); // Native String ends before the adjacent std::wstring.
    std::memset(guts,0,sizeof guts);
    std::memset(pool_slots,0,sizeof pool_slots);
    guts[0]=reinterpret_cast<unsigned>(characters);
    guts[2]=8;
    guts[3]=string_mode==2 ? 2 : (string_mode==4 ? 0x10000 : 0);
    auto native_string=f-0xc4;
    if(string_mode==1) {
        word(native_string)=reinterpret_cast<unsigned>(characters);
        native_string[10]=1; // Borrowed String has no StringGuts ownership.
    } else if(string_mode>=2) word(native_string)=reinterpret_cast<unsigned>(guts);
    // Give both native caches a spare slot; growth and corrupt-cache diagnostics are outside this test.
    word(image+0x11cd68)=0;
    word(image+0x11cd6c)=1;
    word(image+0x11cd74)=reinterpret_cast<unsigned>(&pool_slots[0]);
    word(image+0x120e98+56+4)=0;
    word(image+0x120e98+56+8)=1;
    word(image+0x120e98+56+16)=reinterpret_cast<unsigned>(&pool_slots[1]);
    word(f-4)=3; // State after the original duplicate scan has released its temporary ID.
}
static __declspec(naked) void frame_bridge() {
    __asm {
        push ebp
        call prepare_frame
        add esp,4
        jmp dword ptr [guard_entry]
    }
}
static void __cdecl allocation_marker(unsigned bytes) { require(bytes==0xb0); ++allocations; }
static __declspec(naked) void allocation_bridge() {
    __asm {
        pop eax
        push eax
        call allocation_marker
        add esp,4
        jmp dword ptr [cleanup]
    }
}
static void jump(unsigned rva, void* target) {
    image[rva]=0xe9;
    word(image+rva+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(target)-
        reinterpret_cast<std::uintptr_t>(image+rva+5));
}
int main() {
    require(!rf::Config{}.enabled("multiplayer_capacity"));
    require(rf::parse_config("[fixes]\nmultiplayer_capacity=true\n").enabled("multiplayer_capacity"));
    rf::BuildIdentity identity;
    identity.machine=IMAGE_FILE_MACHINE_I386;
    identity.sha256="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60";
    identity.guid="51c234a4-72ac-40a1-9c6e-752f236961d7";
    identity.age=1;
    require(rf::multiplayer_capacity::supported(identity));
    auto wrong=identity; wrong.age=2; require(!rf::multiplayer_capacity::supported(wrong));
    wrong=identity; wrong.guid[0]='0'; require(!rf::multiplayer_capacity::supported(wrong));
    wrong=identity; wrong.sha256[0]='0'; require(!rf::multiplayer_capacity::supported(wrong));
    wrong=identity; wrong.machine=IMAGE_FILE_MACHINE_AMD64; require(!rf::multiplayer_capacity::supported(wrong));
    image=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x130000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));
    require(image!=nullptr);
    for(const auto& segment:segments) std::memcpy(image+segment.rva,segment.bytes.data(),segment.bytes.size());
    const unsigned delta=reinterpret_cast<unsigned>(image)-0x10000000;
    for(auto rva:relocs) word(image+rva)+=delta;
    word(image+0x6f210)=reinterpret_cast<unsigned>(&release_adapter);
    word(image+0x6f23c)=reinterpret_cast<unsigned>(&invalid_adapter);
    // Retain the original call/return shape while observing the real String::close.
    image[0x19479]=0xe8;
    word(image+0x1947a)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&close_adapter)-
        reinterpret_cast<std::uintptr_t>(image+0x1947e));
    jump(0x18ca0,reinterpret_cast<void*>(&frame_bridge));
    cleanup=image+0x192d6;
    guard_entry=image+0x18e71;
    jump(0x18e76,reinterpret_cast<void*>(&allocation_bridge));
    rf::HookManager manager(image,0x130000);
    auto requests=rf::multiplayer_capacity::hooks_at(reinterpret_cast<std::uintptr_t>(image));
    manager.install("capacity",requests);
    require(FlushInstructionCache(GetCurrentProcess(),image,0x130000)!=FALSE);
    using Entry=void(__thiscall*)(void*,void*,void*);
    const unsigned counts[]={0,1,2,3,4,5,6,7,8,9,0xffffffff};
    for(auto count:counts) for(string_mode=0;string_mode<5;++string_mode) for(unsigned n=0;n<27;++n) {
        for(unsigned i=0;i<11;++i) sys[i]=0xface0000+i;
        sys[1]=count; std::memcpy(before,sys,sizeof sys); allocations=0;
        unsigned v=n;
        for(unsigned i=0;i<3;++i) { modes[i]=v%3; v/=3; releases[i]=0; }
        closes=0;
        reinterpret_cast<Entry>(image+0x18c70)(nullptr,nullptr,nullptr);
        require(closes==1);
        require(allocations==(count<8 ? 1u : 0u));
        require(std::memcmp(before,sys,sizeof sys)==0);
        for(unsigned i=0;i<3;++i) require(releases[i]==(modes[i] ? 1u : 0u));
    }
    manager.remove("capacity");
    require(std::memcmp(image+requests[0].rva,requests[0].expected.data(),requests[0].expected.size())==0);
    image[0x18e71]=0x90;
    bool refused=false;
    try { manager.validate(requests); } catch(const std::exception&) { refused=true; }
    require(refused);
    VirtualFree(image,0,MEM_RELEASE);
    std::puts("PASS: 1485 installed capacity-hook cases; allocation argument, roster preservation, native cleanup, rollback and signature rejection");
}
