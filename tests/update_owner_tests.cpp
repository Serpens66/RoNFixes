#include "fixes/multiplayer_update_completion/callback_owner.hpp"
#include "fixes/multiplayer_update_completion/policy.hpp"
#include <iostream>
#include <memory>
#include <type_traits>
using namespace rf::multiplayer_update_completion;
struct Object { unsigned value; };
unsigned copies, destroys, live;
bool fail_copy, null_copy;
CallbackOwner* reentrant_owner;
void check(bool b) { if (!b) throw std::runtime_error("update callback ownership"); }
void* __fastcall clone(void* source, void*, void* storage) {
    check(storage == nullptr);
    if (fail_copy) throw std::bad_alloc();
    if (null_copy) return nullptr;
    auto result = new Object(*static_cast<Object*>(source));
    ++copies; ++live;
    return result;
}
void __fastcall destroy(void* object, void*, unsigned deallocate) {
    if (deallocate != 1 || !live) std::terminate();
    if (reentrant_owner) reentrant_owner->reset();
    delete static_cast<Object*>(object);
    ++destroys; --live;
}
CallbackOwner retain(Object& source) {
    return CallbackOwner(&source, reinterpret_cast<CallbackOwner::Copy>(clone),
                         reinterpret_cast<CallbackOwner::Destroy>(destroy));
}
int main() { try {
    static_assert(!std::is_copy_constructible_v<CallbackOwner>);
    static_assert(std::is_nothrow_move_constructible_v<CallbackOwner>);
    Object source{42}; unsigned cases = 0;
    {
        auto a = retain(source);
        check(a.get() != &source && static_cast<Object*>(a.get())->value == 42);
        source.value = 7;
        check(static_cast<Object*>(a.get())->value == 42);
        auto b = std::move(a);
        check(!a.get() && b.get() && live == 1);
        b = std::move(b);
        check(b.get() && live == 1);
        ++cases;
    }
    check(live == 0 && copies == destroys);
    {
        auto a = retain(source), b = retain(source);
        auto pointer = b.get();
        a = std::move(b);
        check(a.get() == pointer && !b.get() && live == 1);
        reentrant_owner = &a;
        a.reset();
        reentrant_owner = nullptr;
        check(!a.get() && live == 0);
        a.reset();
        ++cases;
    }
    for (bool null_result : {false, true}) {
        fail_copy = !null_result; null_copy = null_result;
        auto previous = copies;
        bool threw = false;
        try { auto owner = retain(source); }
        catch (const std::exception&) { threw = true; }
        check(threw && live == 0 && copies == previous);
        fail_copy = null_copy = false;
        ++cases;
    }
    // The retained receiver outlives its producer and is released on each decision.
    for (bool leave : {false, true}) {
        auto epoch = std::make_shared<Epoch>();
        Pending pending(epoch, 2, 1000, static_cast<std::int32_t>(0x80040201u));
        auto original = std::make_unique<Object>(Object{99});
        auto retained = retain(*original);
        original.reset();
        check(pending.completed(0x40200, 0, epoch, 1, 100).action == Action::wait);
        if (leave) epoch->invalidate();
        auto d = pending.poll(epoch, 2, 200);
        check(d.action == (leave ? Action::discard : Action::deliver));
        check(static_cast<Object*>(retained.get())->value == 99);
        retained.reset();
        check(pending.poll(epoch, 2, 300).action == Action::already_finished);
        check(live == 0 && copies == destroys);
        ++cases;
    }
    std::cout << "PASS " << cases << " ownership sequences with compiled x86 stubs; no native game code.\n";
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
