// Unit test for the event lines of the network fixes (src/fixes/multiplayer_event_log.hpp): format,
// per-site budget with one suppression notice, the quiet budget and preserved GetLastError.
#include "fixes/multiplayer_event_log.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
std::vector<std::string> lines;
void capture(std::string_view line) noexcept { try { lines.emplace_back(line); } catch (...) {} }
void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }
}

int main() {
    try {
        namespace log = rf::multiplayer_event_log;
        log::set_sink_for_testing(capture);

        log::Budget budget{2};
        SetLastError(1234);
        log::write(budget, "multiplayer_test", "value=%d text=%s", 7, "abc");
        check(GetLastError() == 1234, "GetLastError preserved");
        check(lines.size() == 1 && lines[0].starts_with("multiplayer_test: value=7 text=abc tick_ms="), "format: " + lines.at(0));
        log::write(budget, "multiplayer_test", "second");
        log::write(budget, "multiplayer_test", "third");
        log::write(budget, "multiplayer_test", "fourth");
        check(lines.size() == 3, "budget of 2 plus one notice");
        check(lines[2].starts_with("multiplayer_test: further events suppressed tick_ms="), "suppression notice: " + lines[2]);

        budget.reset();
        log::write(budget, "multiplayer_test", "after reset");
        check(lines.size() == 4 && lines[3].starts_with("multiplayer_test: after reset"), "reset restores the budget");

        log::Budget quiet{1, false};
        log::write(quiet, "multiplayer_once", "first");
        log::write(quiet, "multiplayer_once", "second");
        check(lines.size() == 5 && lines[4].starts_with("multiplayer_once: first"), "quiet budget writes no notice");

        // Overlong messages are cut, never overflow.
        log::Budget wide{1};
        const std::string long_text(1000, 'x');
        log::write(wide, "multiplayer_long", "%s", long_text.c_str());
        check(lines.size() == 6 && lines[5].size() < 450, "long line bounded");

        log::set_sink_for_testing(nullptr);
        std::cout << "event log: PASS\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
