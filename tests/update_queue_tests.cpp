#include "fixes/multiplayer_update_completion/pending_queue.hpp"
#include <iostream>
using namespace rf::multiplayer_update_completion;
unsigned live, delivered;
void check(bool b) { if (!b) throw std::runtime_error("update queue contract"); }
void* __fastcall copy(void* p, void*, void*) { ++live; return new unsigned(*static_cast<unsigned*>(p)); }
void __fastcall destroy(void* p, void*, unsigned flag) {
    if (flag != 1 || !live) std::terminate();
    --live; delete static_cast<unsigned*>(p);
}
CallbackOwner retain(unsigned value) {
    return CallbackOwner(&value, reinterpret_cast<CallbackOwner::Copy>(copy),
                         reinterpret_cast<CallbackOwner::Destroy>(destroy));
}
constexpr auto timeout = static_cast<std::int32_t>(0x80040201u);
int main() { try {
    unsigned cases = 0;
    {
        PendingQueue q;
        auto old = std::make_shared<Epoch>();
        auto a = q.add(old, 2, 100, timeout, retain(1));
        auto b = q.add(old, 3, 100, timeout, retain(2));
        check(!q.completed(a, 0x40200, 0, {old, 1, 0}));
        check(!q.completed(b, 0x40200, 0, {old, 1, 0}));
        auto batch = q.snapshot();
        check(batch.size() == 2);
        auto first = q.poll(batch[0], {old, 3, 10});
        check(first && first->decision.action == Action::deliver);
        ++delivered;
        // Model the receiver leaving/recreating and registering a fresh update.
        old->invalidate(); auto current = std::make_shared<Epoch>();
        auto c = q.add(current, 2, 100, timeout, retain(3));
        check(c != a && c != b && !q.poll(a, {current, 2, 10}));
        auto second = q.poll(batch[1], {current, 2, 10});
        check(second && second->decision.action == Action::discard);
        check(q.snapshot() == std::vector<PendingQueue::Token>{c});
        check(!q.completed(c, 0x40200, 0, {current, 1, 10}));
        auto final = q.poll(c, {current, 2, 20});
        check(final && final->decision.action == Action::deliver);
        ++delivered; check(delivered == 2 && q.snapshot().empty()); ++cases;
    }
    check(live == 0);
    {
        PendingQueue q; auto epoch = std::make_shared<Epoch>();
        auto a = q.add(epoch, 2, 100, timeout, retain(1));
        auto b = q.add(epoch, 2, 100, timeout, retain(2));
        auto first = q.completed(a, timeout, std::nullopt, {epoch, 1, 1});
        check(first && first->decision.result == timeout);
        // A reentrant drain can claim B, while the outer snapshot still contains B.
        auto nested = q.completed(b, 0x40200, 0, {epoch, 2, 1});
        check(nested && nested->decision.action == Action::deliver);
        check(!q.poll(b, {epoch, 2, 2})); ++cases;
    }
    check(live == 0);
    {
        PendingQueue q; auto epoch = std::make_shared<Epoch>();
        auto a = q.add(epoch, 2, 100, timeout, retain(1));
        check(!q.completed(a, 0x40200, 0, {epoch, 1, 1}));
        check(!q.completed(a, timeout, std::nullopt, {epoch, 1, 2}));
        try {
            auto claimed = q.poll(a, {epoch, 2, 3});
            check(claimed && claimed->decision.result == 0);
            throw 42; // A throwing receiver must not retain or requeue its owner.
        } catch (int n) { check(n == 42); }
        check(q.snapshot().empty() && live == 0); ++cases;
    }
    {
        PendingQueue q; auto epoch = std::make_shared<Epoch>();
        auto a = q.add(epoch, 2, 100, timeout, retain(1));
        check(!q.completed(a, 0x40200, 0, {epoch, std::nullopt, 1}));
        auto expired = q.poll(a, {epoch, std::nullopt, 100});
        check(expired && expired->decision.result == timeout); ++cases;
        bool rejected = false;
        std::thread other([&] { try { q.snapshot(); } catch (const std::logic_error&) { rejected = true; } });
        other.join(); check(rejected && q.snapshot().empty()); ++cases;
    }
    check(live == 0);
    std::cout << "PASS " << cases << " queue sequences: lobby replacement, nested claim, receiver exception, timeout, foreign thread.\n";
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
