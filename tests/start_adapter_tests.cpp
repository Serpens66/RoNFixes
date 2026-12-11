#include "fixes/multiplayer_start_attempt/native.hpp"
#include "core/platform.hpp"
#include "fixes/multiplayer_connection_deadline/deadline.hpp"
#include "fixes/multiplayer_connection_deadline/module.hpp"
#include <windows.h>
#include <intrin.h>
#include <array>
#include <cstring>
#include <iostream>
#include <malloc.h>
#include <stdexcept>
#include <thread>

namespace start = rf::multiplayer_start_attempt;
using ConnectionAttempt=rf::multiplayer_connection_deadline::Attempt;
namespace {
std::vector<rf::HookRequest> requests;
std::uintptr_t game{}, proxy{}, service{};
unsigned inner_calls{}, outer_calls{}, deletes{}, scenarios{};
bool throw_copy{};
void require(bool value, const char* reason) { if (!value) throw std::runtime_error(reason); }
std::uintptr_t address(void* p) { return reinterpret_cast<std::uintptr_t>(p); }
std::uintptr_t& field(void* p, unsigned offset) { return *reinterpret_cast<std::uintptr_t*>(static_cast<char*>(p)+offset); }
rf::HookRequest& hook(const char* name) {
    for (auto& request : requests) if (request.name == name) return request;
    throw std::runtime_error("missing hook");
}
void mid(const char* name, safetyhook::Context c) {
    reinterpret_cast<safetyhook::MidHookFn>(hook(name).destination)(c);
}
void* allocate(unsigned size) {
    auto p = _aligned_malloc(size, 16);
    if (!p) throw std::bad_alloc();
    std::memset(p, 0, size); return p;
}
void wide(void* p, unsigned offset, wchar_t value) {
    std::memset(static_cast<char*>(p)+offset, 0, 24);
    *reinterpret_cast<wchar_t*>(static_cast<char*>(p)+offset) = value;
    field(p, offset+16) = value ? 1 : 0;
    field(p, offset+20) = 7;
}
void live(char id = 'a') {
    field(reinterpret_cast<void*>(game), 0x8ab3a0) = 0x12340;
    field(reinterpret_cast<void*>(service), 0) = proxy+0x9adc4;
    field(reinterpret_cast<void*>(service), 0x734) = 1;
    auto p = reinterpret_cast<char*>(service+0x484);
    std::memset(p, 0, 24); *p = id;
    field(p, 16) = 1; field(p, 20) = 15;
    *reinterpret_cast<unsigned char*>(service+0x760) = 1;
}
using CopyHook = void*(__fastcall*)(void*, void*, void*);
using OneHook = void(__fastcall*)(void*, void*, void*);
using TwoHook = void(__fastcall*)(void*, void*, void*, void*);
using DeleteHook = void(__fastcall*)(void*, void*, unsigned);
void* clone(void* p) {
    const auto vt = field(p, 0)-proxy;
    const char* name = vt==0x9c6e4 ? "start_outer_copy" : vt==0x9ada8 ? "cancel_copy" : "start_copy";
    return reinterpret_cast<CopyHook>(hook(name).destination)(p, nullptr, nullptr);
}
void dispose(void* p, bool outer = false) {
    reinterpret_cast<DeleteHook>(hook(outer ? "start_outer_delete" : "start_delete").destination)(p, nullptr, 1);
}
void invoke_inner(void* p) {
    int result = 0;
    reinterpret_cast<OneHook>(hook("start_invoke").destination)(p, nullptr, &result);
}
void invoke_outer(void* p) {
    int status = 0; void* change = nullptr;
    reinterpret_cast<TwoHook>(hook("start_outer_invoke").destination)(p, nullptr, &change, &status);
}
// These are our own compiled stubs. No game function or copied game bytes execute.
void* __fastcall copy_stub(void* self, void*, void*) {
    if (throw_copy) { throw_copy = false; throw std::bad_alloc(); }
    const bool outer = field(self, 0)==proxy+0x9c6e4;
    auto result = allocate(outer ? 0x38 : 0x78);
    std::memcpy(result, self, outer ? 0x38 : 0x78);
    if (outer) field(result, 0x34) = address(clone(reinterpret_cast<void*>(field(self, 0x34))));
    SetLastError(0x55aa); return result;
}
void __fastcall inner_stub(void*, void*, void*) { ++inner_calls; SetLastError(0x123abc); }
void __fastcall outer_stub(void* self, void*, void*, void*) {
    ++outer_calls;
    *reinterpret_cast<unsigned char*>(field(self, 8)+0x498) = 0;
    invoke_inner(reinterpret_cast<void*>(field(self, 0x34)));
}
void __fastcall delete_stub(void* self, void*, unsigned free_memory) {
    ++deletes;
    if (field(self, 0)==proxy+0x9c6e4) dispose(reinterpret_cast<void*>(field(self, 0x34)));
    if (free_memory) _aligned_free(self);
}
void* root(bool cancel = false, wchar_t id = L'a') {
    auto p = allocate(0x78);
    field(p, 0) = proxy+(cancel ? 0x9ada8 : 0x9ad54);
    field(p, 8) = service; wide(p, 0xc, id);
    safetyhook::Context c{}; c.esi = address(p);
    mid(cancel ? "cancel_capture" : "start_capture", c);
    return p;
}
void* outer(void* inner) {
    auto p = allocate(0x38);
    field(p, 0) = proxy+0x9c6e4; field(p, 8) = service+0x2c8;
    field(p, 0x34) = address(clone(inner));
    safetyhook::Context c{}; c.esi = address(p); mid("start_outer_capture", c);
    return p;
}
void service_leave(wchar_t id) {
    std::array<std::uint32_t, 6> text{}; wide(text.data(), 0, id);
    std::array<std::uintptr_t, 2> stack{0, address(text.data())};
    safetyhook::Context c{}; c.ecx = service; c.esp = address(stack.data());
    mid("start_service_leave", c);
}
void init() {
    game = address(VirtualAlloc(nullptr, 0x900000, MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE));
    proxy = address(VirtualAlloc(nullptr, 0x100000, MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE));
    service = address(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE));
    require(game && proxy && service, "synthetic memory allocation");
    rf::multiplayer_connection_deadline::connect_session_tracking();
    start::prepare(game, proxy);
    start::prepare(game, proxy); // retry before any callback/trampoline publication
    bool changed_base_rejected = false;
    try { start::prepare(game+0x1000, proxy); } catch(const std::logic_error&) { changed_base_rejected = true; }
    require(changed_base_rejected && start::healthy(), "preparation rebound existing state");
    requests = start::game_hooks(); auto more = start::proxy_hooks();
    requests.insert(requests.end(), more.begin(), more.end());
    for (auto name : {"start_copy", "cancel_copy", "start_outer_copy"}) *hook(name).original_out = reinterpret_cast<void*>(copy_stub);
    *hook("start_invoke").original_out = reinterpret_cast<void*>(inner_stub);
    *hook("start_outer_invoke").original_out = reinterpret_cast<void*>(outer_stub);
    for (auto name : {"start_delete", "start_outer_delete"}) *hook(name).original_out = reinterpret_cast<void*>(delete_stub);
    bool published_rejected = false;
    try { start::prepare(game, proxy); } catch(const std::logic_error&) { published_rejected = true; }
    require(published_rejected, "preparation accepted published originals");
    live();
}
void session_snapshot() {
    live();auto singleton=reinterpret_cast<void*>(proxy+0xc3a88);
    std::memcpy(singleton,reinterpret_cast<void*>(service),0x9d8);
    SetLastError(0x3344);const auto csr=_mm_getcsr();
    auto snapshot=start::connection_context(0x12340);
    require(snapshot && snapshot->service==proxy+0xc3a88 && snapshot->window==0x12340 && snapshot->lobby==L"a","connection snapshot mismatch");
    require(GetLastError()==0x3344 && _mm_getcsr()==csr,"snapshot changed environment");
    require(!start::connection_context(0) && !start::connection_context(0x99999),"foreign window accepted");
    // The returned ID must survive subsequent native string replacement.
    *reinterpret_cast<char*>(proxy+0xc3a88+0x484)='b';
    auto next=start::connection_context(0x12340);
    require(snapshot->lobby==L"a" && next && next->lobby==L"b","snapshot ID not owned");
    field(singleton,0x734)=0;
    require(!start::connection_context(0x12340) && start::healthy(),"missing lobby handle treated as live or read failure");
    field(singleton,0x734)=1;
    field(reinterpret_cast<void*>(game),0x8ab3a0)=0;
    require(!start::connection_context(0x12340) && start::healthy(),"absent setup accepted");
    live();++scenarios;
}
std::vector<rf::HookRequest> connection_hooks;
static unsigned connection_mode,connection_native_calls,connection_predicate_calls;
int __fastcall connection_predicate(void*,void*) {++connection_predicate_calls;return 0;}
int __fastcall connection_native(void* window,void*) {
    ++connection_native_calls;
    if(connection_mode==1)*reinterpret_cast<char*>(proxy+0xc3a88+0x484)='b';
    if(connection_mode==2){safetyhook::Context c{};c.ecx=proxy+0xc3a88;mid("start_service_stop",c);}
    if(connection_mode==3)field(reinterpret_cast<void*>(proxy+0xc3a88),0x734)=0;
    if(connection_mode==4)field(reinterpret_cast<void*>(game),0x8ab3a0)=0x55550;
    const auto result=reinterpret_cast<int(__fastcall*)(void*,void*)>(connection_hooks[1].destination)(&window,nullptr);
    require(result==0,"connection predicate should end waiting");
    safetyhook::Context c{};c.ebx=address(window);c.eax=1;c.eip=17;c.esi=9;
    reinterpret_cast<safetyhook::MidHookFn>(connection_hooks[3].destination)(c);
    if(connection_mode==0){require(c.eip==17 && c.esi==9,"live result redirected");return 1;}
    require(c.eip==game+0x1bd005 && c.esi==0,"changed session reported success");return 0;
}
void connected_session() {
    connection_hooks=rf::multiplayer_connection_deadline::hooks(game);
    *connection_hooks[0].original_out=reinterpret_cast<void*>(connection_native);
    *connection_hooks[1].original_out=reinterpret_cast<void*>(connection_predicate);
    auto check=reinterpret_cast<int(__fastcall*)(void*,void*)>(connection_hooks[0].destination);
    alignas(4) std::array<unsigned char,0x2000> window{};
    for(connection_mode=0;connection_mode<5;++connection_mode){
        live();std::memcpy(reinterpret_cast<void*>(proxy+0xc3a88),reinterpret_cast<void*>(service),0x9d8);
        field(reinterpret_cast<void*>(game),0x8ab3a0)=address(window.data());
        connection_native_calls=connection_predicate_calls=0;
        require(check(window.data(),nullptr)==(connection_mode==0?1:0),"connection session result");
        require(connection_native_calls==1,"native check not invoked exactly once");
        require(connection_predicate_calls==(connection_mode==0?1u:0u),"retired session reached original predicate");
        require(!ConnectionAttempt::matches_session(window.data(),proxy+0xc3a88,L"a"),"connection interval leaked");
        ++scenarios;
    }
    live();field(reinterpret_cast<void*>(proxy+0xc3a88),0x734)=0;
    connection_native_calls=0;
    require(check(reinterpret_cast<void*>(0x12340),nullptr)==0 && connection_native_calls==0,"missing entry session reached game code");
    live();++scenarios;
}
void session_retirement() {
    for(unsigned boundary=0;boundary<6;++boundary){
        live();
        ConnectionAttempt waiting(reinterpret_cast<void*>(0x12340),0);
        waiting.bind_session(service,L"a");
        // Delivery completes a callback, not the later connection interval.
        auto callback=root();invoke_inner(callback);dispose(callback);
        require(!waiting.retired(),"delivery retired live connection");
        ConnectionAttempt nested(reinterpret_cast<void*>(0x77770),1);
        nested.bind_session(service,L"b");
        safetyhook::Context c{};c.eax=c.ecx=c.edi=service;
        SetLastError(0x9876);const auto csr=_mm_getcsr();
        if(boundary==0)mid("start_manager_leave",c);
        if(boundary==1)service_leave(L'a');
        if(boundary==2)mid("start_service_stop",c);
        if(boundary==3)mid("start_service_destroy",c);
        if(boundary==4){c.ecx=0x12340;mid("start_window_close",c);}
        if(boundary==5){c.esi=0x12340;mid("start_modal_return",c);}
        require(waiting.retired(),"lifecycle event missed suspended connection");
        require(nested.retired()==(boundary==0||boundary==2||boundary==3),"targeted retirement crossed lobby/window");
        require(GetLastError()==0x9876 && _mm_getcsr()==csr,"observer changed native environment");
        require(start::healthy(),"observer degraded tracking");++scenarios;
    }
    bool rejected=false;
    try{start::set_session_observers({});}catch(const std::logic_error&){rejected=true;}
    require(rejected,"live observer replacement accepted");
}
void normal() {
    session_snapshot();
    connected_session();
    session_retirement();
    for (bool cancel : {false, true}) for (unsigned boundary = 0; boundary != 8; ++boundary) {
        live(); const auto before_inner = inner_calls, before_outer = outer_calls;
        auto original = root(cancel); auto local = outer(original); auto queued = clone(local);
        require(GetLastError()==0x55aa, "preserve original Copy LastError");
        dispose(local, true); dispose(original);
        safetyhook::Context c{}; c.eax = service; c.ecx = service; c.edi = service;
        void* newer = nullptr; DWORD protection{};
        if (boundary == 1) mid("start_manager_leave", c);
        if (boundary == 2) service_leave(L'a');
        if (boundary == 3) mid("start_service_stop", c);
        if (boundary == 4) {
            mid("start_service_destroy", c);
            require(VirtualProtect(reinterpret_cast<void*>(service), 0x1000, PAGE_NOACCESS, &protection), "protect retired service");
        }
        if (boundary == 5) { c.ecx = 0x12340; mid("start_window_close", c); }
        if (boundary == 6) { c.esi = 0x12340; mid("start_modal_return", c); }
        if (boundary == 7) newer = root(!cancel);
        invoke_outer(queued); invoke_outer(queued);
        if (boundary == 4) { DWORD unused{}; require(VirtualProtect(reinterpret_cast<void*>(service), 0x1000, protection, &unused), "restore service"); }
        require(inner_calls-before_inner == (boundary ? 0u : 1u), "inner delivery count");
        require(outer_calls-before_outer == (boundary ? 0u : 1u), "outer delivery count");
        require(*reinterpret_cast<unsigned char*>(service+0x760)==(boundary ? 1 : 0), "stale outer changed update flag");
        dispose(queued, true);
        if (newer) { invoke_inner(newer); require(inner_calls==before_inner+1, "new generation damaged"); dispose(newer); }
        require(start::healthy(), "unexpected degraded protection"); ++scenarios;
    }
    live(); auto valid = root(); service_leave(L'b');
    const auto before = inner_calls;
    invoke_inner(valid); require(inner_calls==before+1, "old-ID Leave invalidated current request"); dispose(valid); ++scenarios;
    live(); auto wrong_id = root(false, L'b'); invoke_inner(wrong_id);
    require(inner_calls==before+2, "synchronous mismatch error suppressed"); dispose(wrong_id); ++scenarios;
    live(); auto original = root(); throw_copy = true; bool thrown = false;
    try { (void)clone(original); } catch (const std::bad_alloc&) { thrown = true; }
    require(thrown && start::healthy(), "native copy exception swallowed or degraded tracking");
    auto copied = clone(original); dispose(original); invoke_inner(copied); dispose(copied); ++scenarios;
    auto unknown = allocate(0x78); field(unknown, 0) = proxy+0x9b364;
    const auto before_unknown = inner_calls, before_delete = deletes;
    invoke_inner(unknown); dispose(unknown);
    require(inner_calls==before_unknown+1 && deletes==before_delete+1, "unknown callback changed"); ++scenarios;
    live(); const auto csr = _mm_getcsr(); _mm_setcsr((csr & ~0x6000u)|0x4000u);
    SetLastError(0x7654); original = root();
    require(GetLastError()==0x7654 && _mm_getcsr()==((csr & ~0x6000u)|0x4000u), "bookkeeping changed environment");
    invoke_inner(original); require(GetLastError()==0x123abc, "original invoke effects lost");
    _mm_setcsr(csr); dispose(original); ++scenarios;
    std::vector<std::pair<void**,void*>> saved;
    for(auto& request:requests) if(request.original_out) {
        saved.emplace_back(request.original_out,*request.original_out); *request.original_out=nullptr;
    }
    bool used_rejected=false;
    try { start::prepare(game,proxy); } catch(const std::logic_error&) { used_rejected=true; }
    for(auto [slot,value]:saved) *slot=value;
    require(used_rejected,"used registry accepted reinitialization after pointer removal"); ++scenarios;
    require(start::healthy(), "normal suite degraded");
}
void degraded(const std::string& mode) {
    auto p = root(); const auto before = inner_calls;
    if (mode == "thread") { std::thread other([&] { invoke_inner(p); }); other.join(); }
    else if (mode == "read") {
        DWORD previous{}; require(VirtualProtect(reinterpret_cast<void*>(service), 0x1000, PAGE_NOACCESS, &previous), "protect live service");
        invoke_inner(p); DWORD unused{}; VirtualProtect(reinterpret_cast<void*>(service), 0x1000, previous, &unused);
    } else if (mode == "encoding") {
        *reinterpret_cast<unsigned char*>(service+0x484) = 0xff; invoke_inner(p);
    } else if(mode=="session_read" || mode=="session_encoding") {
        auto singleton=reinterpret_cast<void*>(proxy+0xc3a88);
        std::memcpy(singleton,reinterpret_cast<void*>(service),0x9d8);
        DWORD previous{};
        if(mode=="session_read")require(VirtualProtect(singleton,0x9d8,PAGE_NOACCESS,&previous),"protect singleton");
        else *reinterpret_cast<unsigned char*>(proxy+0xc3a88+0x484)=0xff;
        require(!start::connection_context(0x12340),"unreadable singleton accepted");
        if(mode=="session_read"){DWORD unused{};require(VirtualProtect(singleton,0x9d8,previous,&unused),"restore singleton");}
        require(!start::healthy(),"snapshot failure not latched");
        invoke_inner(p);
    } else throw std::runtime_error("unknown failure scenario");
    require(inner_calls==before+1 && !start::healthy(), "unavailable evidence treated as stale");
    require(!start::connection_context(0x12340),"degraded tracking accepted connection session");
    invoke_inner(p); require(inner_calls==before+2, "degraded fallback not sticky");
    dispose(p); ++scenarios;
}
}
int main(int argc, char** argv) {
    try {
        const auto log = std::filesystem::temp_directory_path() / (L"RoNFixes-StartAdapter-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L".log");
        rf::configure_runtime_log(log);
        init(); if (argc == 1) normal(); else degraded(argv[1]);
        const auto log_bytes = rf::read_file(log);
        const std::string text(reinterpret_cast<const char*>(log_bytes.data()),log_bytes.size());
        for(auto event:{"MPSTART seq=", "event=root_start", "detail=tracked"})
            require(text.find(event)!=text.npos,"missing start trace");
        if(argc==1) {
            for(auto event:{"event=root_cancel", "event=copy", "event=outer_dispatch", "event=inner_result", "detail=stale", "detail=duplicate", "event=service_destroy"})
                require(text.find(event)!=text.npos,"incomplete callback trace");
        } else require(text.find("protection degraded; component=start_callbacks")!=text.npos,"missing health failure trace");
        std::cout << "PASS " << scenarios << " adapter scenarios using synthetic data and compiled stubs; no game code or installed hooks.\n";
        VirtualFree(reinterpret_cast<void*>(service), 0, MEM_RELEASE);
        VirtualFree(reinterpret_cast<void*>(proxy), 0, MEM_RELEASE);
        VirtualFree(reinterpret_cast<void*>(game), 0, MEM_RELEASE);
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
