#include "core/platform.hpp"
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include "fixes/setupwin_save_load/attempt.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
namespace rf::save_load { std::vector<HookRequest> hooks_at(std::uintptr_t); void test_defer(safetyhook::Context&); }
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
        auto requests=rf::save_load::hooks_at(reinterpret_cast<std::uintptr_t>(image));
        check(requests.size()==3,"three audited hooks required");
        alignas(8) std::uint8_t stack[1024]{};
        const auto parent=reinterpret_cast<std::uintptr_t>(stack+768);
        const auto child=reinterpret_cast<std::uintptr_t>(stack+128);
        void* setup=reinterpret_cast<void*>(0x12345678);
        *reinterpret_cast<void**>(parent-0x28)=setup;
        *reinterpret_cast<std::uintptr_t*>(child)=parent;
        *reinterpret_cast<std::uintptr_t*>(child+4)=reinterpret_cast<std::uintptr_t>(image)+0x1bdb27;
        *reinterpret_cast<std::uintptr_t*>(child+8)=parent-0x120;
        // At the transition this local is a Workshop-ID part, no longer GameInfo::this.
        *reinterpret_cast<std::uintptr_t*>(child-0x28)=0;
        rf::save_load::Attempt attempt{nullptr,setup,0,nullptr,rf::save_load::Phase::reading};
        rf::save_load::current=&attempt;
        safetyhook::Context context{}; context.ebp=child; context.edi=0x2468; context.eip=17;
        *reinterpret_cast<std::uintptr_t*>(child+4)+=1;
        rf::save_load::test_defer(context); check(context.eip==17,"unrelated metadata caller is not changed");
        *reinterpret_cast<std::uintptr_t*>(child+4)-=1;
        rf::save_load::test_defer(context);
        check(attempt.phase==rf::save_load::Phase::deferred && attempt.frame==parent && attempt.package==reinterpret_cast<void*>(0x2468),"exact native frame linked");
        check(context.eip==reinterpret_cast<std::uintptr_t>(image)+0x1d6fd0,"resume at native SEH cleanup");
        rf::save_load::current=nullptr;
        rf::HookManager manager(image,pe->OptionalHeader.SizeOfImage);
        bool rejected=false;
        image[0x1d6f8d]^=1;
        try { rf::save_load::hooks_at(reinterpret_cast<std::uintptr_t>(image)); } catch(const std::exception&) { rejected=true; }
        image[0x1d6f8d]^=1;
        check(rejected && manager.count()==0,"whole-transition mismatch must reject before hooks");
        bool rolled_back=false;
        try { manager.install_test_failure("save",requests,2); } catch(const std::exception&) { rolled_back=true; }
        check(rolled_back && !*requests[0].original_out && manager.count()==0,"three-hook rollback and receiver reset");
        manager.install("save",requests);
        check(manager.count()==3 && *requests[0].original_out,"actual game-prologue trampoline installation");
        manager.remove("save");
        check(!*requests[0].original_out,"clear original after removal");
        for(const auto& hook:requests) check(!std::memcmp(image+hook.rva,hook.expected.data(),hook.expected.size()),"restore actual image bytes");
        VirtualFree(image,0,MEM_RELEASE); image=nullptr;
        std::cout<<"PASS: rebased audited image, full native guards, all three real hooks, partial rollback; no game code executed\n";
        return 0;
    } catch(const std::exception& ex) { if(image) VirtualFree(image,0,MEM_RELEASE); std::cerr<<ex.what()<<'\n'; return 1; }
}
