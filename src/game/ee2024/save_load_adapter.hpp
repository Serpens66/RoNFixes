#pragma once
#include <cstdint>
namespace rf::ee2024 {
// ABI and ordering are documented in the SetupWin fix contract for build 14787288.
class SaveModAdapter {
    std::uintptr_t base_;
    template<class T> static T& field(std::uintptr_t address) { return *reinterpret_cast<T*>(address); }
    template<class F> F native(std::uint32_t rva) const { return reinterpret_cast<F>(base_+rva); }
    std::uintptr_t game() const { return field<std::uintptr_t>(base_+0x8061ec); }
public:
    explicit SaveModAdapter(std::uintptr_t base) : base_(base) {}
    void commit(void* package) const {
        auto active=native<void* (__cdecl*)()>(0x623c10)();
        auto target=reinterpret_cast<std::uintptr_t>(package);
        if(active && (!package || field<std::uint64_t>(reinterpret_cast<std::uintptr_t>(active)+8)!=field<std::uint64_t>(target+8)))
            native<void (__cdecl*)()>(0x1a98b0)();
        if(!package) return;
        const auto dropdown=native<bool (__thiscall*)(void*)>(0x635c20);
        if(dropdown(package) && field<std::uint8_t>(target+0x151)) return;
        field<std::uint8_t>(target+0x151)=dropdown(package)?1:0;
        native<int (__thiscall*)(void*,void*)>(0x1a9ad0)(reinterpret_cast<void*>(game()+0x4b0),package);
        native<void (__thiscall*)(void*)>(0x1a9a60)(reinterpret_cast<void*>(game()+0x4b0));
        auto graph=field<std::uintptr_t>(base_+0xa335a0);
        auto table=field<std::uintptr_t>(graph);
        int device=0;
        reinterpret_cast<void (__thiscall*)(void*,int*,bool)>(field<std::uintptr_t>(table+0x74))(reinterpret_cast<void*>(graph),&device,false);
        graph=field<std::uintptr_t>(base_+0xa335a0);
        table=field<std::uintptr_t>(graph);
        reinterpret_cast<void (__thiscall*)(void*,int,bool)>(field<std::uintptr_t>(table+0x78))(reinterpret_cast<void*>(graph),device,true);
    }
};
}
