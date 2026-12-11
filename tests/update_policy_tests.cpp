#include "fixes/multiplayer_update_completion/policy.hpp"
#include <iostream>
using namespace rf::multiplayer_update_completion;
constexpr auto timeout = static_cast<std::int32_t>(0x80040201u);
constexpr auto failed = static_cast<std::int32_t>(0x80004005u);
void check(bool value) { if (!value) throw std::runtime_error("update completion policy"); }
int main() { try {
    unsigned cases = 0;
    auto epoch = std::make_shared<Epoch>();
    // Recorded first-create sequence: service succeeds while member is still at 1.
    {
        Pending p(epoch, 2, 15000, timeout);
        check(p.completed(0x40200, 0, epoch, 1, 4000).action == Action::wait);
        check(p.poll(epoch, 1, 4100).action == Action::wait);
        auto ready = p.poll(epoch, 2, 4200);
        check(ready.action == Action::deliver && ready.result == 0);
        check(p.poll(epoch, 2, 4300).action == Action::already_finished);
        ++cases;
    }
    // Both publication orders, with and without an intervening newer version.
    for (bool data_first : {false, true}) for (std::uint64_t observed : {2ull, 3ull}) {
        Pending p(epoch, 2, 15000, timeout);
        if (data_first) check(p.poll(epoch, observed, 100).action == Action::wait);
        auto d = p.completed(0x40200, 1, epoch, data_first ? observed : 1, 200);
        if (!data_first) {
            check(d.action == Action::wait);
            d = p.poll(epoch, observed, 300);
        }
        check(d.action == Action::deliver && d.result == 1);
        ++cases;
    }
    // Concurrent requests retain their individual service result, even with newer data.
    {
        Pending a(epoch, 4, 1000, timeout), b(epoch, 5, 1000, timeout);
        check(a.completed(0x40200, 0, epoch, 3, 100).action == Action::wait);
        auto bad = b.completed(0x40200, failed, epoch, 5, 200);
        check(bad.action == Action::deliver && bad.result == failed);
        check(a.poll(epoch, 5, 200).action == Action::deliver);
        ++cases;
    }
    for (bool replace : {false, true}) {
        auto old = std::make_shared<Epoch>();
        Pending p(old, 2, 1000, timeout);
        check(p.completed(0x40200, 0, old, 1, 100).action == Action::wait);
        auto current = replace ? std::make_shared<Epoch>() : old;
        if (!replace) old->invalidate();
        check(p.poll(current, 99, 200).action == Action::discard);
        check(p.poll(old, 99, 300).action == Action::already_finished);
        ++cases;
    }
    {
        Pending p(epoch, 2, 1000, timeout);
        auto d = p.completed(timeout, std::nullopt, epoch, 99, 200);
        check(d.action == Action::deliver && d.result == timeout);
        ++cases;
    }
    for (auto observed : {std::optional<std::uint64_t>{}, std::optional<std::uint64_t>{1}}) {
        Pending p(epoch, 2, 1000, timeout);
        check(p.completed(0x40200, 0, epoch, observed, 999).action == Action::wait);
        auto d = p.poll(epoch, observed, 1000);
        check(d.action == Action::deliver && d.result == timeout);
        ++cases;
    }
    {
        Pending p(epoch, 2, 1000, timeout);
        check(p.completed(0x40200, 0, epoch, 1, 100).action == Action::wait);
        check(p.completed(0x40200, failed, epoch, 1, 200).action == Action::wait);
        auto d = p.poll(epoch, 2, 300);
        check(d.action == Action::deliver && d.result == 0);
        ++cases;
    }
    check(published_ordinal(5, 4) == 4);
    check(published_ordinal(5, 5) == 5);
    check(!published_ordinal(5, 6));
    check(!published_ordinal(5, 0xffffffffu));
    check(!published_ordinal(0x80000000ull, 0));
    check(!published_ordinal(0x100000000ull, 0));
    ++cases;
    std::cout << "PASS " << cases << " update policy sequences; no native adapter or game execution.\n";
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
