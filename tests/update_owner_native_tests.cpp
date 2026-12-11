#include "fixes/multiplayer_update_completion/callback_owner.hpp"
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>
#include <new>
#include "update_owner_native_fixture.hpp"
using rf::multiplayer_update_completion::CallbackOwner;
extern "C" void __cdecl __CxxFrameHandler3();
extern "C" { std::uintptr_t rf_update_owner_original_handler; void rf_update_owner_handler(); }
unsigned cookie = 0x61a037bf, allocated, released, child_copies, child_deletes, fail_stage;
bool inline_child;
void check(bool b) { if (!b) throw std::runtime_error("native update ownership"); }
void* __cdecl allocate(unsigned size) {
    check(size == 64);
    if (fail_stage == 1) throw std::bad_alloc();
    auto p = ::operator new(size); ++allocated; return p;
}
void __cdecl release(void* p, unsigned size) {
    if (!p || size != 64) std::terminate();
    ++released; ::operator delete(p);
}
struct Child { void** table; unsigned payload; };
void* __fastcall copy_child(void* source, void*, void* storage) {
    if (fail_stage == 2) throw 42;
    ++child_copies;
    if (inline_child) { memcpy(storage, source, sizeof(Child)); return storage; }
    return new Child(*static_cast<Child*>(source));
}
void __fastcall delete_child(void* p, void*, unsigned deallocate) {
    ++child_deletes;
    if (deallocate) delete static_cast<Child*>(p);
}
__declspec(naked) void check_cookie() { __asm {
    cmp ecx,cookie
    jne broken
    ret
broken:
    int 3
    ret
} }
template<class T> void put(unsigned char* p, unsigned offset, T value) { memcpy(p + offset, &value, sizeof(value)); }
template<class T> T get(void* p, unsigned offset) { T value; memcpy(&value, static_cast<unsigned char*>(p)+offset, sizeof(value)); return value; }
int main() { try {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    auto image = static_cast<unsigned char*>(VirtualAlloc(nullptr, 0xc0000, MEM_RESERVE|MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    check(image != nullptr);
    for (const auto& segment : segments) memcpy(image+segment.rva, segment.bytes.data(), segment.bytes.size());
    for (auto r : relocations) *reinterpret_cast<unsigned*>(image+r) +=
        static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(image)-0x10000000);
    auto jump = [&](unsigned r, void* target) {
        image[r] = 0xe9;
        put(image, r+1, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(target)-reinterpret_cast<std::uintptr_t>(image+r+5)));
    };
    jump(0x86496, reinterpret_cast<void*>(allocate));
    jump(0x864c6, reinterpret_cast<void*>(release));
    jump(0x86488, reinterpret_cast<void*>(check_cookie));
    jump(0x8789f, reinterpret_cast<void*>(__CxxFrameHandler3));
    put(image, 0xb2024, cookie);
    rf_update_owner_original_handler = reinterpret_cast<std::uintptr_t>(image+0x8d7c5);
    // SafeSEH entry in our executable, followed by the unchanged original handler.
    put(image, 0x385e6, reinterpret_cast<void*>(rf_update_owner_handler));
    FlushInstructionCache(GetCurrentProcess(), image, 0xc0000);
    auto copy = reinterpret_cast<CallbackOwner::Copy>(image+0x385e0);
    auto destroy = reinterpret_cast<CallbackOwner::Destroy>(image+0x38570);
    void* vtable[5]{reinterpret_cast<void*>(copy_child), nullptr, nullptr, nullptr, reinterpret_cast<void*>(delete_child)};
    unsigned cases = 0;
    for (bool chat : {false, true}) for (unsigned version : {2u, 0xffffffffu}) for (bool use_inline : {false, true}) {
        inline_child = use_inline;
        Child inner{vtable, 91};
        alignas(4) unsigned char source[64]{};
        put(source, 8, 0x12345678u); put(source, 0x34, &inner);
        source[0x38] = chat; put(source, 0x3c, version);
        {
            CallbackOwner owner(source, copy, destroy);
            check(get<unsigned>(owner.get(), 8) == 0x12345678u);
            check(get<unsigned char>(owner.get(), 0x38) == static_cast<unsigned char>(chat));
            check(get<unsigned>(owner.get(), 0x3c) == version);
            auto child = get<Child*>(owner.get(), 0x34);
            inner.payload = 0;
            check(child != &inner && child->payload == 91);
        }
        check(allocated == released && child_copies == child_deletes);
        ++cases;
    }
    for (unsigned stage : {1u, 2u}) {
        fail_stage = stage;
        Child inner{vtable, 7}; alignas(4) unsigned char source[64]{};
        put(source, 0x34, &inner);
        bool caught = false;
        try { CallbackOwner owner(source, copy, destroy); }
        catch (const std::bad_alloc&) { caught = stage == 1; }
        catch (int value) { caught = stage == 2 && value == 42; }
        check(caught && allocated == released && child_copies == child_deletes);
        ++cases;
    }
    fail_stage = 0;
    {
        alignas(4) unsigned char source[64]{};
        CallbackOwner owner(source, copy, destroy);
        check(get<void*>(owner.get(), 0x34) == nullptr);
    }
    check(allocated == released && child_copies == child_deletes); ++cases;
    VirtualFree(image, 0, MEM_RELEASE);
    std::cout << "PASS " << cases << " original Copy/Delete/EH sequences; allocator and inner callback are test adapters.\n";
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
