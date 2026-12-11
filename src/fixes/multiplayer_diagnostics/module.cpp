#include "core/module.hpp"
#include "core/platform.hpp"
#include <intrin.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <optional>
#include <sstream>

namespace rf::multiplayer_diagnostics {
namespace {
std::atomic<unsigned long long> sequence{0};
std::atomic<unsigned long long> attempts{0};

bool copy(std::uintptr_t source, void* target, std::size_t size) noexcept {
    SIZE_T count{};
    return source && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(source), target, size, &count) && count==size;
}
template<class T> bool read(std::uintptr_t address, T& value) noexcept { return copy(address,&value,sizeof(value)); }
std::uintptr_t pointer(std::uintptr_t address) noexcept {
    std::uintptr_t result{};
    return read(address,result) ? result : 0;
}
void number(std::ostringstream& out, const char* key, std::uintptr_t value) {
    out<<' '<<key<<"=0x"<<std::hex<<value<<std::dec;
}
void roster_summary(std::ostringstream& out) {
    const auto library=GetModuleHandleW(L"CrossplayNetLib.dll");
    if(!library) { out<<" roster=module_absent"; return; }
    // Read-only audit: validate the separate network image before using its layout.
    const auto identity=inspect_binary(module_path(library));
    if(identity.sha256!="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60" ||
       identity.guid!="51c234a4-72ac-40a1-9c6e-752f236961d7" || identity.age!=1) {
        out<<" roster=unsupported_network_image"; return;
    }
    const auto game=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    const auto sys=pointer(game+0xa335c8);
    number(out,"netsys",sys);
    if(!sys) { out<<" roster=absent"; return; }
    const auto table=pointer(sys);
    if(table!=reinterpret_cast<std::uintptr_t>(library)+0x7637c) {
        out<<" roster=unexpected_vtable"; return;
    }
    std::uint32_t count{},flags{};
    std::array<std::uint32_t,3> members{},again{};
    if(!read(sys+4,count) || !read(sys+0x58,flags) ||
       !copy(sys+0x12c,members.data(),sizeof(members))) {
        out<<" roster=unreadable"; return;
    }
    number(out,"native_player_count",count); number(out,"net_flags",flags);
    // Sample the audited proxy/FSM chain at the same lobby boundaries as the roster.
    // A successful create callback alone cannot prove the state at a later send.
    number(out,"local_player",pointer(sys+0x28));
    const auto proxy_library=GetModuleHandleW(L"CrossplayProxy.dll");
    if(proxy_library) {
        const auto proxy_identity=inspect_binary(module_path(proxy_library));
        if(proxy_identity.machine==IMAGE_FILE_MACHINE_I386 &&
           proxy_identity.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc" &&
           proxy_identity.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191" && proxy_identity.age==1) {
            std::uintptr_t service{},network{},state{},state_table{};
            if(!read(sys+0xcc,service) || !service) out<<" game_network=service_absent_or_unreadable";
            else if(!read(service+0x208,network)) out<<" game_network=unreadable";
            else if(!network) out<<" game_network=absent";
            else {
                number(out,"game_network",network);
                if(!read(network+0x150,state) || !state || !read(state,state_table))
                    out<<" network_state=absent_or_unreadable";
                else {
                    number(out,"network_state",state);
                    const auto proxy_base=reinterpret_cast<std::uintptr_t>(proxy_library);
                    if(state_table>=proxy_base && state_table-proxy_base<proxy_identity.image_size)
                        number(out,"network_state_vtable_rva",state_table-proxy_base);
                    else out<<" network_state_vtable=outside_proxy";
                }
            }
        } else out<<" game_network=unsupported_proxy_image";
    } else out<<" game_network=module_absent";
    // The fixed-size playerlist cache survives vanilla disconnect; observe only its count.
    std::uint32_t cached_lists{};
    if(read(sys+0x328,cached_lists)) number(out,"cached_playerlist_count",cached_lists);
    else out<<" cached_playerlist_count=unreadable";
    // The native roster and LobbyDTO vector are distinct; never infer one from the other.
    const auto begin=members[0],end=members[1],capacity=members[2];
    if(end<begin || capacity<end || (end-begin)%0x60 || (capacity-begin)%0x60 ||
       (!begin && (end || capacity))) {
        out<<" lobby_members=invalid_header"; return;
    }
    if(!copy(sys+0x12c,again.data(),sizeof(again)) || again!=members) {
        out<<" lobby_members=changed_during_read"; return;
    }
    number(out,"lobby_member_count",(end-begin)/0x60);
    out<<" roster=observed";
}
void boolean(std::ostringstream& out, std::uintptr_t address) {
    std::uint8_t value{};
    if(read(address,value)) out<<" success="<<static_cast<unsigned>(value);
    else out<<" success=unreadable";
}
void manager(std::ostringstream& out, std::uintptr_t address) {
    number(out,"manager",address);
    std::array<std::uint8_t,0xd0> bytes{};
    if(!copy(address,bytes.data(),bytes.size())) { out<<" state=unreadable"; return; }
    const auto u32=[&](std::size_t offset) { std::uint32_t value; std::memcpy(&value,bytes.data()+offset,4); return value; };
    out<<" index="<<static_cast<std::int32_t>(u32(0xc4))
       <<" joined_length="<<u32(0xa4)<<" pending_length="<<u32(0xbc)
       <<" host="<<unsigned(bytes[0xc8])<<" abort="<<unsigned(bytes[0xc9])
       <<" joining="<<unsigned(bytes[0xca])<<" creating="<<unsigned(bytes[0xcb])
       <<" updating="<<unsigned(bytes[0xcc])<<" leaving="<<unsigned(bytes[0xcd])
       <<" failed="<<unsigned(bytes[0x7d]);
}
void error_text(std::ostringstream& out, std::uintptr_t address) {
    // Copy the audited game's 24-byte string layout, never instantiate its STL type.
    std::array<std::uint32_t,6> header{};
    if(!copy(address,header.data(),sizeof(header))) { out<<" error=unreadable"; return; }
    const auto length=header[4], capacity=header[5];
    if(length>capacity || (capacity<8 && length>7)) { out<<" error=invalid_layout"; return; }
    const auto count=std::min<std::uint32_t>(length,2048);
    std::wstring text(count,L'\0');
    if(count && !copy(capacity<8 ? address : header[0],text.data(),count*sizeof(wchar_t))) {
        out<<" error=unreadable"; return;
    }
    out<<" error_length="<<length<<" error=\"";
    for(unsigned char c:utf8(text)) {
        if(c=='"' || c=='\\') out<<'\\'<<c;
        else if(c<32 || c==127) out<<' '; // Keep each event on exactly one line.
        else out<<c;
    }
    out<<'"';
    if(length>count) out<<" error_truncated=1";
}
enum class Event { ui_begin, create_enter, create_rejected_index, service_dispatch, service_error,
    created_enter, created_done, leave_enter, leave_empty, leave_cancel, leave_done, leave_error,
    ui_callback, ui_modal_done, update_completed, update_version_compare,
    join_requested, join_notification, display_room, setup_enter, host_migrated };
constexpr std::array names{"ui_begin","create_enter","create_rejected_index","service_dispatch","service_error",
    "created_enter","created_done","leave_enter","leave_empty","leave_cancel","leave_done","leave_error",
    "ui_callback","ui_modal_done","update_completed","update_version_compare",
    "join_requested","join_notification","display_room","setup_enter","host_migrated"};

std::optional<bool> same_lobby_user(std::uintptr_t left, std::uintptr_t right) {
    std::array<std::uint32_t,6> first{}, second{};
    if (!read(left,first) || !read(right,second) || !first[4] || !second[4] ||
        first[4]>first[5] || second[4]>second[5] || first[4]>128 || second[4]>128) {
        return std::nullopt;
    }
    std::array<wchar_t,128> first_id{}, second_id{};
    if (!copy(first[5]<8?left:first[0],first_id.data(),first[4]*sizeof(wchar_t)) ||
        !copy(second[5]<8?right:second[0],second_id.data(),second[4]*sizeof(wchar_t))) {
        return std::nullopt;
    }
    return first[4]==second[4] && first_id==second_id;
}

void observe(Event event, const safetyhook::Context& context) noexcept {
    // MidHook preserves CPU context; preserve the additional process/thread state used by logging.
    alignas(16) unsigned char floating_state[512];
    _fxsave(floating_state);
    const DWORD last_error=GetLastError();
    try {
        std::ostringstream out;
        out<<"MPDIAG seq="<<++sequence<<" tick_ms="<<GetTickCount64()<<" tid="<<GetCurrentThreadId()
           <<" event="<<names[static_cast<std::size_t>(event)];
        switch(event) {
        case Event::update_completed: case Event::update_version_compare: {
            const auto capture=context.ecx;
            number(out,"capture",capture);
            const auto proxy=pointer(capture);
            number(out,"proxy",proxy);
            auto scalar=[&](const char* key,std::uintptr_t address) {
                std::uint32_t value{};
                if(read(address,value)) number(out,key,value); else out<<' '<<key<<"=unreadable";
            };
            scalar("expected_version",capture+0x34);
            scalar("current_version",proxy+0x474);
            scalar("current_lobby",proxy+0x46c);
            std::uintptr_t event_address{};
            bool have_event=false;
            if(event==Event::update_completed) {
                std::int32_t status{};
                if(read(context.esp+8,status)) {
                    number(out,"dispatcher_status",static_cast<std::uint32_t>(status));
                    // Timeout dispatch supplies no state-change object.
                    have_event=status>=0 && read(context.esp+4,event_address);
                } else out<<" dispatcher_status=unreadable";
            } else {
                event_address=context.edx; have_event=true;
                scalar("observed_version",context.esi+0xf4);
            }
            if(have_event && event_address) {
                number(out,"state_change",event_address);
                scalar("original_result",event_address+4);
                scalar("event_lobby",event_address+8);
                scalar("async_context",event_address+0x14);
            } else out<<" state_change=unavailable";
            break;
        }
        case Event::ui_begin:
            out<<" attempt="<<++attempts; number(out,"ui",context.ecx); break;
        case Event::create_enter: case Event::leave_enter:
            manager(out,context.ecx); break;
        case Event::create_rejected_index: case Event::leave_empty: case Event::leave_cancel:
            manager(out,context.esi); break;
        case Event::service_dispatch:
            number(out,"service",context.edi); break;
        case Event::service_error:
            manager(out,pointer(context.ecx)); error_text(out,context.esp+4); break;
        case Event::created_enter:
            manager(out,context.ecx); boolean(out,context.esp+8); break;
        case Event::created_done:
            manager(out,context.edi); boolean(out,context.ebp+12); break;
        case Event::leave_done:
            manager(out,context.eax); break;
        case Event::leave_error: {
            manager(out,pointer(context.ecx)); std::uint32_t code{};
            if(read(context.esp+4,code)) number(out,"error_code",code); else out<<" error_code=unreadable";
            break;
        }
        case Event::ui_callback:
            number(out,"ui",pointer(context.ecx)); number(out,"state_address",pointer(context.ecx+4));
            boolean(out,context.esp+8); break;
        case Event::ui_modal_done:
            number(out,"ui",context.edi); boolean(out,context.edi+8); break;
        case Event::join_requested: case Event::join_notification: case Event::display_room:
        case Event::setup_enter: case Event::host_migrated: {
            const auto game=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            const auto instance=pointer(game+0x8c4b40);
            manager(out,pointer(pointer(pointer(instance))+0x28));
            const auto sys=pointer(game+0xa335c8);
            if(sys) {
                number(out,"net_flags",pointer(sys+0x58));
                number(out,"native_count",pointer(sys+4));
                const auto local=pointer(sys+0x28), host=pointer(sys+0x2c);
                out<<" local_present="<<bool(local)<<" host_present="<<bool(host)
                   <<" local_is_host="<<bool(local && local==host);
            }
            if(event==Event::join_notification) {
                const auto dto=static_cast<std::uintptr_t>(context.ecx);
                const auto caller=pointer(context.esp);
                if(caller>=game) number(out,"caller_rva",caller-game);
                const auto joined_user_is_owner = same_lobby_user(dto,dto+0x78);
                out << " result=" << unsigned(context.edx&0xff) << " joined_user_is_owner=";
                if (joined_user_is_owner) out << *joined_user_is_owner;
                else out << "unavailable";
                out << " owner_length=" << pointer(dto+0x88);
            }
            break;
        }
        }
        // Sample at existing UI/lobby boundaries, without extra hooks or game calls.
        if(event==Event::ui_modal_done || event==Event::leave_enter || event==Event::created_done)
            try { roster_summary(out); }
            catch(...) { out<<" roster=observer_error"; } // Keep the main lobby event if this optional sample fails.
        runtime_event(out.str());
    } catch(...) { runtime_event("MPDIAG event=observer_error"); }
    SetLastError(last_error);
    _fxrstor(floating_state);
}
template<Event event> void hook(safetyhook::Context& context) { observe(event,context); }
}
ModuleCheck check(const BuildIdentity& identity) {
    if(!is_ee2024(identity)) return {Status::unsupported_build,"Unsupported diagnostic build"};
    return {Status::ok,"Observed host create/leave contracts; no multiplayer repair"};
}
std::vector<HookRequest> hooks(const BuildIdentity&) {
    return {
        {"mp_ui_begin",0x55ec70,{0x55,0x8b,0xec,0x64,0xa1,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::ui_begin>)},
        {"mp_create_enter",0x640940,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::create_enter>)},
        {"mp_create_rejected_index",0x64099b,{0x8d,0x8d,0x88,0xfe,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::create_rejected_index>)},
        {"mp_service_dispatch",0x640fe7,{0x8b,0xcf,0xff,0x50,0x38},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::service_dispatch>)},
        {"mp_service_error",0xff4b0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::service_error>)},
        {"mp_created_enter",0x6400e0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::created_enter>)},
        {"mp_created_done",0x640514,{0x8b,0x4d,0xf4,0x64,0x89,0x0d,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::created_done>)},
        {"mp_leave_enter",0x640750,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::leave_enter>)},
        {"mp_leave_empty",0x640807,{0x8b,0x4f,0x24,0x85,0xc9},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::leave_empty>)},
        {"mp_leave_cancel",0x6408e6,{0xff,0xd3,0x8b,0xc8,0x8b,0x10},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::leave_cancel>)},
        {"mp_leave_done",0xff6ce,{0x8b,0x4f,0x2c,0x5f,0x85,0xc9},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::leave_done>)},
        {"mp_leave_error",0xff770,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::leave_error>)},
        {"mp_ui_callback",0xbc150,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::ui_callback>)},
        {"mp_ui_modal_done",0x55f031,{0x80,0x7f,0x08,0,0x0f,0x84,0x91,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::ui_modal_done>)},
        {"mp_join_requested",0x55f4e0,{0x55,0x8b,0xec,0x64,0xa1,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::join_requested>)},
        {"mp_join_notification",0x562780,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::join_notification>)},
        {"mp_display_room",0x55c180,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::display_room>)},
        {"mp_setup_enter",0x1c67f0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::setup_enter>)},
        {"mp_host_migrated",0x5516c0,{0x55,0x8b,0xec,0x64,0xa1,0,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::host_migrated>)}
    };
}
}

namespace rf::multiplayer_diagnostics {
bool is_proxy(const BuildIdentity& identity) {
    return identity.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"
        && identity.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191" && identity.age==1 && identity.machine==IMAGE_FILE_MACHINE_I386;
}
std::vector<HookRequest> proxy_hooks() {
    return {
        {"mp_update_completed",0x35910,{0x55,0x8b,0xec,0x83,0xec,0x10},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::update_completed>)},
        {"mp_update_version_compare",0x35a3b,{0x8b,0x86,0xf4,0,0,0},HookKind::mid_hook,reinterpret_cast<void*>(hook<Event::update_version_compare>)}
    };
}

namespace {
enum class ChatEvent {
    requested, search, found, create, created, joined, missing_descriptor,
    join_rejected, no_network_client, party_joined, party_created, published, leave
};
constexpr std::array chat_names{
    "requested","search","found","create","created","joined","missing_descriptor",
    "join_rejected","no_network_client","party_joined","party_created","published","leave"
};
template<ChatEvent event>
void observe_chat(safetyhook::Context& context) noexcept {
    alignas(16) unsigned char floating_state[512];
    _fxsave(floating_state);
    const DWORD last_error=GetLastError();
    try {
        std::ostringstream out;
        out<<"MPCHAT seq="<<++sequence<<" tick_ms="<<GetTickCount64()
           <<" stage="<<chat_names[static_cast<std::size_t>(event)];
        constexpr bool branch=event==ChatEvent::missing_descriptor || event==ChatEvent::join_rejected ||
                              event==ChatEvent::no_network_client;
        std::uint8_t joining{};
        if(read((branch?context.esi:context.ecx)+0x934,joining))
            out<<" joining="<<unsigned(joining);
        if constexpr(event==ChatEvent::found || event==ChatEvent::created ||
                     event==ChatEvent::joined || event==ChatEvent::published) {
            std::uint32_t status{};
            if(read(context.esp+4,status)) number(out,"status",status);
        }
        if constexpr(event==ChatEvent::party_joined || event==ChatEvent::party_created)
            boolean(out,context.esp+4);
        runtime_event(out.str());
    } catch(...) { runtime_event("MPCHAT stage=observer_error"); }
    SetLastError(last_error);
    _fxrstor(floating_state);
}
}

std::vector<HookRequest> chat_proxy_hooks() {
    const std::vector<std::uint8_t> entry{0x55,0x8b,0xec,0x6a,0xff};
    const std::vector<std::uint8_t> clear_joining{0xc6,0x86,0x34,0x09,0,0,0};
    return {
        {"mp_chat_requested",0x1a800,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::requested>)},
        {"mp_chat_search",0x1abb0,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::search>)},
        {"mp_chat_found",0x1ae80,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::found>)},
        {"mp_chat_create",0x1bca0,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::create>)},
        {"mp_chat_created",0x1c010,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::created>)},
        {"mp_chat_joined",0x1b2c0,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::joined>)},
        {"mp_chat_missing_descriptor",0x1b3b1,clear_joining,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::missing_descriptor>)},
        {"mp_chat_join_rejected",0x1b8ea,clear_joining,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::join_rejected>)},
        {"mp_chat_no_network_client",0x1b565,clear_joining,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::no_network_client>)},
        {"mp_chat_party_joined",0x1b9e0,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::party_joined>)},
        {"mp_chat_party_created",0x1c550,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::party_created>)},
        {"mp_chat_published",0x1ca60,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::published>)},
        {"mp_chat_leave",0x1cce0,entry,HookKind::mid_hook,reinterpret_cast<void*>(observe_chat<ChatEvent::leave>)}
    };
}
}
