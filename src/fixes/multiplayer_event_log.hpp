#pragma once
#include "core/platform.hpp"
#include <windows.h>
#include <intrin.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <string_view>

// Event lines of the network fixes for game tests. A hook writes a line only when it changes the
// native outcome, so lines are rare. Each call site still has a fixed budget: a case that repeats
// (a PC with a broken WinINet, a near-rollover vote timer) must not flood the log or keep the game
// thread busy with file writes. Lines go to the RONModBase runtime log of the plugin (patch.log).
namespace rf::multiplayer_event_log {
using Sink = void (*)(std::string_view) noexcept;
inline std::atomic<Sink> test_sink{nullptr};
// Tests capture lines here; without a sink the line goes to the runtime log, which is a no-op
// before the plugin host configured it.
inline void set_sink_for_testing(Sink sink) noexcept { test_sink.store(sink); }

class Budget {
    std::atomic<unsigned> used_{};
    unsigned limit_;
    bool notice_;
public:
    explicit constexpr Budget(unsigned limit, bool notice = true) : limit_(limit), notice_(notice) {}
    // 0: write the line, 1: write the suppression notice instead, 2: write nothing.
    unsigned take() noexcept {
        const auto n = used_.fetch_add(1, std::memory_order_relaxed);
        return n < limit_ ? 0u : (n == limit_ && notice_) ? 1u : 2u;
    }
    void reset() noexcept { used_.store(0, std::memory_order_relaxed); }
};

inline void emit(std::string_view line) noexcept {
    if (const auto sink = test_sink.load()) sink(line);
    else runtime_event(line);
}

// format must not contain the site name; the line becomes "<site>: <message> tick_ms=<GetTickCount64>".
inline void write(Budget& budget, const char* site, const char* format, ...) noexcept {
    const auto state = budget.take();
    if (state == 2) return;
    // Mid hooks restore the CPU registers only; native code around them may rely on the x87/SSE state
    // and on GetLastError, which the formatting and the file write can change.
    alignas(16) unsigned char floating_state[512];
    _fxsave(floating_state);
    const DWORD last_error = GetLastError();
    char line[384];
    int used = std::snprintf(line, sizeof line, "%s: ", site);
    if (used < 0) used = 0;
    if (used > static_cast<int>(sizeof line) - 1) used = static_cast<int>(sizeof line) - 1;   // overlong site name
    if (state == 1) {
        std::snprintf(line + used, sizeof line - used, "further events suppressed");
    } else {
        va_list args;
        va_start(args, format);
        std::vsnprintf(line + used, sizeof line - used, format, args);
        va_end(args);
    }
    std::string_view text(line);
    char stamped[sizeof line + 32];
    const int length = std::snprintf(stamped, sizeof stamped, "%.*s tick_ms=%llu", static_cast<int>(text.size()), text.data(),
                                     static_cast<unsigned long long>(GetTickCount64()));
    if (length > 0) emit(std::string_view(stamped, static_cast<std::size_t>(length) < sizeof stamped ? static_cast<std::size_t>(length) : sizeof stamped - 1));
    SetLastError(last_error);
    _fxrstor(floating_state);
}
}
