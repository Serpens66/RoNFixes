#include "module.hpp"
#include "core/platform.hpp"
#include <array>
#include <cstring>
#include <string>

namespace rf::multiplayer_timeout_identity {
namespace {
constexpr unsigned no_candidate=8;
struct Candidate {
    void* player{};
    std::wstring id;
    unsigned last_pulse{};
    bool valid{};
};
struct Frame;
thread_local Frame* active=nullptr;
struct Frame {
    Frame* parent;
    void* sys;
    std::array<Candidate,8> candidates;
    unsigned count{}, processing{no_candidate};
    explicit Frame(void* value):parent(active),sys(value) {active=this;}
    ~Frame(){active=parent;}
    Frame(const Frame&)=delete;
    Frame& operator=(const Frame&)=delete;
};
void* original_pulse{};
void* original_constructor{};
std::uintptr_t capture_return,capture_empty,selection_return,notify_return,loop_next,destroy_player;
template<class T> T read(const void* object,unsigned offset) noexcept {
    T value;
    std::memcpy(&value,static_cast<const unsigned char*>(object)+offset,sizeof value);
    return value;
}
const wchar_t* id_text(const void* id) noexcept {
    return read<unsigned>(id,20)<8 ? static_cast<const wchar_t*>(id) : read<const wchar_t*>(id,0);
}
bool processing_in_parent(const Frame& frame,const void* player) noexcept {
    for(auto parent=frame.parent;parent;parent=parent->parent) {
        if(parent->sys!=frame.sys || parent->processing>=parent->count)continue;
        const auto& candidate=parent->candidates[parent->processing];
        if(candidate.valid && candidate.player==player)return true;
    }
    return false;
}
void __fastcall check_pulse(void* sys,void*) {
    // Scope owned IDs across the original function, including nested callbacks.
    Frame frame(sys);
    reinterpret_cast<void(__thiscall*)(void*)>(original_pulse)(sys);
}
void* __fastcall construct_player(void* player,void*) {
    // A new object at a retained address invalidates the previous incarnation.
    for(auto frame=active;frame;frame=frame->parent)
        for(unsigned i=0;i<frame->count;++i)
            if(frame->candidates[i].player==player)frame->candidates[i].valid=false;
    return reinterpret_cast<void*(__thiscall*)(void*)>(original_constructor)(player);
}
unsigned __cdecl capture(void* sys,const unsigned* indices,unsigned count) noexcept {
    auto frame=active;
    if(!frame || frame->sys!=sys || count>8)return 0;
    frame->count=count;
    const auto roster_count=read<unsigned>(sys,4);
    if(roster_count>8)return 0;
    try {
        for(unsigned i=0;i<count;++i) {
            auto& candidate=frame->candidates[i];
            if(indices[i]>=roster_count)continue;
            auto player=read<unsigned char*>(sys,8+4*indices[i]);
            if(!player || processing_in_parent(*frame,player))continue;
            const auto length=read<unsigned>(player,0x3c);
            if(!length)continue;
            candidate.id.assign(id_text(player+0x2c),length);
            candidate.player=player;
            candidate.last_pulse=read<unsigned>(player,0xa0);
            candidate.valid=true;
        }
        return count;
    } catch(...) {
        for(auto& candidate:frame->candidates)candidate.valid=false;
        runtime_event("mp_timeout_identity: snapshot failed; this timeout batch skipped");
        return 0;
    }
}
void* __cdecl resolve(void* sys,unsigned ordinal,unsigned* current_index) noexcept {
    auto frame=active;
    *current_index=0;
    if(!frame || frame->sys!=sys || ordinal>=frame->count)return nullptr;
    frame->processing=no_candidate;
    const auto& candidate=frame->candidates[ordinal];
    if(!candidate.valid || processing_in_parent(*frame,candidate.player))return nullptr;
    const auto count=read<unsigned>(sys,4);
    if(count>8)return nullptr;
    for(unsigned i=0;i<count;++i) {
        auto player=read<unsigned char*>(sys,8+4*i);
        // Only inspect object memory obtained from the current live roster.
        if(player!=candidate.player)continue;
        if(read<unsigned>(player,0xa0)!=candidate.last_pulse
            || read<unsigned>(player,0x3c)!=candidate.id.size())return nullptr;
        if(std::memcmp(id_text(player+0x2c),candidate.id.data(),candidate.id.size()*2)!=0)return nullptr;
        *current_index=i;
        frame->processing=ordinal;
        return player;
    }
    return nullptr;
}
__declspec(naked) void capture_candidates() {
    __asm {
        push edi
        push dword ptr [ebp-68h]
        push esi
        call capture
        add esp,12
        mov edi,eax
        mov eax,[ebp-68h]
        xor ebx,ebx
        test edi,edi
        jz empty
        jmp dword ptr [capture_return]
    empty:
        jmp dword ptr [capture_empty]
    }
}
__declspec(naked) void select_candidate() {
    __asm {
        lea eax,[ebp-10h]
        push eax
        push ebx
        push esi
        call resolve
        add esp,12
        mov [ebp-18h],eax
        test eax,eax
        jz skip
        jmp dword ptr [selection_return]
    skip:
        jmp dword ptr [loop_next]
    }
}
__declspec(naked) void notify_candidate() {
    __asm {
        lea eax,[ebp-10h]
        push eax
        push ebx
        push esi
        call resolve
        add esp,12
        test eax,eax
        jz skip
        mov ecx,[esi+5ch]
        push eax
        mov eax,[ecx]
        call dword ptr [eax+20h]
        jmp dword ptr [notify_return]
    skip:
        jmp dword ptr [loop_next]
    }
}
__declspec(naked) void remove_candidate() {
    __asm {
        lea eax,[ebp-10h]
        push eax
        push ebx
        push esi
        call resolve
        add esp,12
        test eax,eax
        jz skip
        // Local removal needs no wire index conversion; preserve native release=0.
        push 0
        push eax
        mov ecx,esi
        call dword ptr [destroy_player]
    skip:
        jmp dword ptr [loop_next]
    }
}
}
bool supported(const BuildIdentity& identity) {
    return identity.machine==IMAGE_FILE_MACHINE_I386
        && identity.sha256=="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60"
        && identity.guid=="51c234a4-72ac-40a1-9c6e-752f236961d7" && identity.age==1;
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    capture_return=base+0x1a636;capture_empty=base+0x1a854;selection_return=base+0x1a655;
    notify_return=base+0x1a7e3;loop_next=base+0x1a843;destroy_player=base+0x18a90;
    return {
        {"timeout_context",0x1a2e0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(check_pulse),&original_pulse},
        {"timeout_constructor_identity",0x273a0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(construct_player),&original_constructor},
        {"timeout_capture",0x1a62c,{0x33,0xdb,0x85,0xff,0x0f,0x8e,0x1e,0x02,0x00,0x00},HookKind::inline_hook,reinterpret_cast<void*>(capture_candidates)},
        {"timeout_select",0x1a640,{0x8b,0x04,0x98,0x89,0x45,0xf0,0x8b,0x44,0x86,0x08,0x89,0x45,0xe8,0x85,0xc0},HookKind::inline_hook,reinterpret_cast<void*>(select_candidate)},
        {"timeout_notify",0x1a7d4,{0x8b,0x4e,0x5c,0x8b,0x55,0xf0,0x8b,0x01,0xff,0x74,0x96,0x08,0xff,0x50,0x20},HookKind::inline_hook,reinterpret_cast<void*>(notify_candidate)},
        {"timeout_remove",0x1a7e3,{0x8d,0x45,0xe1,0x8b,0xce,0x50,0x8b,0x45,0xe8,0x83,0xc0,0x2c,0x50,0xe8,0xbb,0xcd,0xff,0xff,0x6a,0x00,0x8d,0x45,0xe0,0x8b,0xce,0x50,0xe8,0x4e,0xe1,0xff,0xff},HookKind::inline_hook,reinterpret_cast<void*>(remove_candidate)}
    };
}
}
