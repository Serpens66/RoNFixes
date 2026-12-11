#include "core/platform.hpp"
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include "fixes/multiplayer_start_attempt/native.hpp"
#include <array>
#include <intrin.h>
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
namespace rf::multiplayer_diagnostics { std::vector<HookRequest> hooks(const rf::BuildIdentity&); bool is_proxy(const rf::BuildIdentity&); std::vector<HookRequest> proxy_hooks(); std::vector<HookRequest> chat_proxy_hooks(); }
static void check(bool value,const char* text) { if(!value) throw std::runtime_error(text); }
int wmain(int argc,wchar_t** argv) {
    std::uint8_t* image=nullptr;
    try {
        check(argc==2,"expected audited EXE path");
        auto file=rf::read_file(argv[1]);
        auto identity=rf::inspect_pe(file); identity.sha256=rf::sha256(file);
        check(rf::is_ee2024(identity),"wrong fixture image identity");
        auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data());
        auto pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(file.data()+dos->e_lfanew);
        image=static_cast<std::uint8_t*>(VirtualAlloc(nullptr,pe->OptionalHeader.SizeOfImage,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
        check(image!=nullptr,"allocation failed");
        std::memcpy(image,file.data(),pe->OptionalHeader.SizeOfHeaders);
        auto sections=IMAGE_FIRST_SECTION(pe);
        for(unsigned i=0;i<pe->FileHeader.NumberOfSections;++i)
            std::memcpy(image+sections[i].VirtualAddress,file.data()+sections[i].PointerToRawData,sections[i].SizeOfRawData);
        auto reloc=pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
        auto delta=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image)-pe->OptionalHeader.ImageBase);
        for(std::uint32_t pos=reloc.VirtualAddress;pos<reloc.VirtualAddress+reloc.Size;) {
            auto block=reinterpret_cast<IMAGE_BASE_RELOCATION*>(image+pos);
            check(block->SizeOfBlock>=sizeof(*block),"invalid reloc block");
            auto entries=reinterpret_cast<WORD*>(block+1);
            for(unsigned i=0;i<(block->SizeOfBlock-sizeof(*block))/2;++i) {
                auto type=entries[i]>>12;
                check(type==IMAGE_REL_BASED_ABSOLUTE || type==IMAGE_REL_BASED_HIGHLOW,"unexpected reloc");
                if(type==IMAGE_REL_BASED_HIGHLOW) *reinterpret_cast<DWORD*>(image+block->VirtualAddress+(entries[i]&0xfff))+=delta;
            }
            pos+=block->SizeOfBlock;
        }
        // Never call game code: use the private image only for exact guards and trampoline preparation.
        auto requests=rf::multiplayer_diagnostics::hooks(identity);
        check(requests.size()==19,"nineteen audited observation points");
        rf::HookManager manager(image,pe->OptionalHeader.SizeOfImage);
        auto original=image[requests[0].rva]; image[requests[0].rva]^=1;
        bool rejected=false;
        try { manager.install("mp",requests); } catch(const std::exception&) { rejected=true; }
        image[requests[0].rva]=original;
        check(rejected && manager.count()==0,"mismatched byte rejected before activation");
        bool rolled_back=false;
        try { manager.install_test_failure("mp",requests,7); } catch(const std::exception&) { rolled_back=true; }
        check(rolled_back && manager.count()==0,"partial diagnostic activation rolled back");
        manager.install("mp",requests); check(manager.count()==19,"actual game hook sites prepared");
        manager.remove("mp");
        for(const auto& hook:requests) check(!std::memcmp(image+hook.rva,hook.expected.data(),hook.expected.size()),"original bytes restored");
        rf::multiplayer_start_attempt::prepare(reinterpret_cast<std::uintptr_t>(image),0x10000000);
        auto start_requests=rf::multiplayer_start_attempt::game_hooks();
        check(start_requests.size()==3,"three start game boundaries");
        manager.install("mp",requests);
        for(unsigned i=0;i<start_requests.size();++i) {
            bool failure=false;
            try { manager.install_test_failure("start",start_requests,i); } catch(const std::exception&) { failure=true; }
            check(failure && manager.count()==19,"start rollback damaged existing diagnostics");
            for(const auto& h:start_requests) check(!std::memcmp(image+h.rva,h.expected.data(),h.expected.size()),"start bytes not restored");
        }
        manager.install("start",start_requests);check(manager.count()==requests.size()+start_requests.size(),"combined EXE diagnostic/start installation");
        manager.remove("start");check(manager.count()==19,"removing start damaged diagnostics");manager.remove("mp");
        for(const auto& h:start_requests) check(!std::memcmp(image+h.rva,h.expected.data(),h.expected.size()),"final start bytes not restored");
        std::cout<<"PASS relocated EXE: 19 diagnostic plus 3 start hooks; all 3 start activation boundaries rolled back while diagnostics remain installed. No game code executed.\n";
        VirtualFree(image,0,MEM_RELEASE); image=nullptr;

        auto proxy_file=rf::read_file(std::filesystem::path(argv[1]).parent_path()/L"CrossplayProxy.dll");
        auto proxy_identity=rf::inspect_pe(proxy_file); proxy_identity.sha256=rf::sha256(proxy_file);
        check(rf::multiplayer_diagnostics::is_proxy(proxy_identity),"proxy identity");
        auto wrong_proxy=proxy_identity; ++wrong_proxy.age;
        check(!rf::multiplayer_diagnostics::is_proxy(wrong_proxy),"proxy age mismatch rejected");
        auto proxy_dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(proxy_file.data());
        auto proxy_pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(proxy_file.data()+proxy_dos->e_lfanew);
        image=static_cast<std::uint8_t*>(VirtualAlloc(nullptr,proxy_identity.image_size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
        check(image!=nullptr,"proxy fixture allocation");
        auto proxy_sections=IMAGE_FIRST_SECTION(proxy_pe);
        for(unsigned i=0;i<proxy_pe->FileHeader.NumberOfSections;++i)
            std::memcpy(image+proxy_sections[i].VirtualAddress,proxy_file.data()+proxy_sections[i].PointerToRawData,proxy_sections[i].SizeOfRawData);
        auto proxy_requests=rf::multiplayer_diagnostics::proxy_hooks();
        const auto chat_requests=rf::multiplayer_diagnostics::chat_proxy_hooks();
        {
            rf::HookManager proxy_manager(image,proxy_identity.image_size);
            bool rollback=false;
            try { proxy_manager.install_test_failure("proxy",proxy_requests,1); } catch(const std::exception&) { rollback=true; }
            check(rollback && proxy_manager.count()==0,"proxy partial installation rollback");
            proxy_manager.install("proxy",proxy_requests);
            proxy_manager.install("chat",chat_requests);
            check(proxy_manager.count()==proxy_requests.size()+chat_requests.size(),"chat and update diagnostics coexist");
            proxy_manager.remove("chat"); proxy_manager.remove("proxy");
            for(const auto& h:chat_requests) check(!std::memcmp(image+h.rva,h.expected.data(),h.expected.size()),"chat bytes restored");
            for(const auto& h:proxy_requests) check(!std::memcmp(image+h.rva,h.expected.data(),h.expected.size()),"proxy bytes restored");
        }
        VirtualFree(image,0,MEM_RELEASE); image=nullptr;

        const auto log=std::filesystem::temp_directory_path()/(L"RoNFixes-MPTest-"+std::to_wstring(GetCurrentProcessId())+L".log");
        rf::configure_runtime_log(log);
        std::array<std::uint8_t,0xd0> state{};
        const auto address=reinterpret_cast<std::uintptr_t>(state.data());
        std::int32_t index=-1; std::memcpy(state.data()+0xc4,&index,4); state[0xcb]=1;
        std::array<std::uintptr_t,2> capture{address,0x1234};
        std::array<std::uint32_t,8> stack{};
        // Error callback owns an inline wchar string by value after the return address.
        std::memcpy(stack.data()+1,L"failed",12); stack[5]=6; stack[6]=7;
        safetyhook::Context context{};
        context.ecx=reinterpret_cast<std::uintptr_t>(capture.data()); context.esp=reinterpret_cast<std::uintptr_t>(stack.data());
        context.eip=0x4567; context.eflags=0x202;
        const auto before=context;
        SetLastError(0x12345678); const auto mxcsr=_mm_getcsr();
        reinterpret_cast<safetyhook::MidHookFn>(requests[4].destination)(context);
        check(GetLastError()==0x12345678 && _mm_getcsr()==mxcsr,"LastError and floating control preserved");
        check(!std::memcmp(&before,&context,sizeof(context)),"entire provided context preserved");
        const std::wstring long_error=L"Create failure 0x892356c9\r\nquoted \"message\"";
        stack[1]=reinterpret_cast<std::uintptr_t>(long_error.data()); stack[5]=static_cast<std::uint32_t>(long_error.size()); stack[6]=stack[5];
        reinterpret_cast<safetyhook::MidHookFn>(requests[4].destination)(context);
        context.ecx=1; context.esp=1;
        reinterpret_cast<safetyhook::MidHookFn>(requests[4].destination)(context);

        std::array<std::uint32_t,0x49c/4> proxy_state{};
        std::array<std::uint32_t,0x38/4> proxy_capture{};
        std::array<std::uint32_t,6> event_data{};
        std::array<std::uint32_t,0xf8/4> member{};
        proxy_capture[0]=reinterpret_cast<std::uintptr_t>(proxy_state.data()); proxy_capture[0x34/4]=7;
        proxy_state[0x474/4]=8; member[0xf4/4]=8;
        event_data[1]=0x89236223; event_data[2]=0x123456;
        context={}; context.ecx=reinterpret_cast<std::uintptr_t>(proxy_capture.data());
        context.esp=reinterpret_cast<std::uintptr_t>(stack.data());
        stack[1]=reinterpret_cast<std::uintptr_t>(event_data.data()); stack[2]=0x40200;
        const auto proxy_before=context;
        SetLastError(0x76543210);
        reinterpret_cast<safetyhook::MidHookFn>(proxy_requests[0].destination)(context);
        check(GetLastError()==0x76543210 && _mm_getcsr()==mxcsr && !std::memcmp(&proxy_before,&context,sizeof(context)),"proxy observer preserves context");
        context.edx=stack[1]; context.esi=reinterpret_cast<std::uintptr_t>(member.data());
        reinterpret_cast<safetyhook::MidHookFn>(proxy_requests[1].destination)(context);
        stack[1]=1; stack[2]=0x80040201;
        reinterpret_cast<safetyhook::MidHookFn>(proxy_requests[0].destination)(context);

        // Observe native-looking input through the registered join hook. A failed
        // read must not look like a confirmed mismatch, and IDs stay out of logs.
        std::array<std::uint32_t,0x90/4> join_dto{};
        auto owner = join_dto.data() + 0x78/4;
        std::memcpy(join_dto.data(), L"userA", 5*sizeof(wchar_t));
        join_dto[4]=5; join_dto[5]=7;
        std::memcpy(owner, L"userA", 5*sizeof(wchar_t));
        owner[4]=5; owner[5]=7;
        auto join_observer = reinterpret_cast<safetyhook::MidHookFn>(requests[15].destination);
        context.ecx=reinterpret_cast<std::uintptr_t>(join_dto.data());
        context.esp=reinterpret_cast<std::uintptr_t>(stack.data());
        context.edx=1;
        join_observer(context);
        std::memcpy(owner, L"userB", 5*sizeof(wchar_t));
        join_observer(context);
        owner[0]=1; owner[5]=15; // Length is plausible but the heap data is unreadable.
        join_observer(context);

        // Execute only our synthetic function, to exercise the real MidHook and ECX preservation.
        std::array<std::uint8_t,10> code{0x55,0x8b,0xec,0x6a,0xff,0x83,0xc4,0x04,0x5d,0xc3};
        image=static_cast<std::uint8_t*>(VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
        check(image!=nullptr,"synthetic allocation"); std::memcpy(image,code.data(),code.size());
        {
            rf::HookManager fixture(image,4096); auto request=requests[1]; request.rva=0;
            fixture.install("synthetic",std::span(&request,1));
            reinterpret_cast<void (__fastcall*)(void*,void*)>(image)(state.data(),nullptr);
            fixture.remove("synthetic");
        }
        VirtualFree(image,0,MEM_RELEASE); image=nullptr;
        auto bytes=rf::read_file(log); std::string text(bytes.begin(),bytes.end());
        check(text.find("event=service_error")!=text.npos && text.find("error=\"failed\"")!=text.npos,"inline native error string decoded");
        check(text.find("0x892356c9  quoted \\\"message\\\"")!=text.npos,"heap string and line escaping decoded");
        check(text.find("error=unreadable")!=text.npos,"invalid address is observational failure only");
        check(text.find("event=create_enter")!=text.npos && text.find("index=-1")!=text.npos,"real MidHook received manager in ECX");
        check(text.find("original_result=0x89236223")!=text.npos,"original SDK error retained");
        check(text.find("expected_version=0x7")!=text.npos && text.find("observed_version=0x8")!=text.npos,"both member versions retained");
        check(text.find("dispatcher_status=0x80040201 state_change=unavailable")!=text.npos,"timeout does not read invalid event");
        check(text.find("result=1 joined_user_is_owner=1 owner_length=5")!=text.npos,"confirmed matching IDs");
        check(text.find("result=1 joined_user_is_owner=0 owner_length=5")!=text.npos,"confirmed different IDs");
        check(text.find("result=1 joined_user_is_owner=unavailable owner_length=5")!=text.npos,"unreadable ID is not a mismatch");
        check(text.find("userA")==text.npos && text.find("userB")==text.npos,"join observation omits IDs");
        std::cout<<"PASS: 19 rebased native sites, rollback, CPU context, safe string reads, real synthetic hook; no game code executed\n";
        return 0;
    } catch(const std::exception& ex) { if(image) VirtualFree(image,0,MEM_RELEASE); std::cerr<<ex.what()<<'\n'; return 1; }
}
