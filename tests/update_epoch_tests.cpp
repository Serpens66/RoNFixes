#include "fixes/multiplayer_update_completion/lobby_epoch.hpp"
#include <iostream>
using namespace rf::multiplayer_update_completion;
void check(bool value) { if (!value) throw std::runtime_error("update epoch contract"); }
template<class F> void rejects(F f) { bool caught=false; try { f(); } catch (const std::logic_error&) { caught=true; } check(caught); }
int main() { try {
    unsigned cases = 0;
    LobbyEpoch life;
    auto a = life.begin_game(); life.increment(1);
    check(life.returned(a, 0, 123) && life.published(1) == 1);
    life.increment(2); check(life.published(2) == 2); ++cases;
    // Chat/foreign handle clear must not retire game or reset its counter.
    check(!life.clearing(456,123) && a.epoch->active() && life.issued()==2); ++cases;
    auto clear = life.clearing(123,123);
    check(clear && !a.epoch->active() && !life.published(2));
    life.cleared_game(*clear,0);
    auto b = life.begin_game(); life.increment(1);
    check(life.returned(b,0,123) && b.epoch != a.epoch && life.published(1)==1);
    check(!life.returned(a,0,123) && life.current()==b.epoch); ++cases;
    // A failed attempt does not reset the native counter. A later attempt must
    // inherit the observed history, even when the native handle is reused.
    auto c = life.begin_game(); life.increment(2);
    check(!b.epoch->active() && life.returned(c,-1,0) && !c.epoch->active());
    auto d = life.begin_game(); life.increment(3);
    check(life.returned(d,0,123) && life.issued()==3 && life.published(3)==3); ++cases;
    rejects([&]{life.increment(5);}); check(life.issued()==3);
    life.increment(4); rejects([&]{life.returned(d,0,0);}); ++cases;
    auto old_clear = life.clearing(123,123);
    auto e = life.begin_game();
    rejects([&]{life.cleared_game(*old_clear,0);});
    check(life.current()==e.epoch && life.issued()==4); ++cases;
    LobbyEpoch empty;
    auto null_clear = empty.clearing(0,0);
    check(null_clear.has_value()); empty.cleared_game(*null_clear,0); ++cases;
    life.retire(); check(!e.epoch->active() && !life.published(4)); ++cases;
    std::cout << "PASS " << cases << " lobby epoch/counter sequences; no native hooks.\n";
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
