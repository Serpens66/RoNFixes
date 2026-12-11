#include "fixes/multiplayer_start_attempt/lifecycle.hpp"
#include "fixes/multiplayer_start_attempt/native_strings.hpp"
#include "fixes/multiplayer_start_attempt/identity.hpp"
#include "fixes/multiplayer_start_attempt/thread_bound.hpp"
#include <iostream>
#include <thread>
using namespace rf::multiplayer_start_attempt;
void require(bool value) { if (!value) throw std::runtime_error("start lifecycle contract"); }
int main() {
    try {
        const Context a{1, 2, L"lobby-a"}, b{1, 2, L"lobby-b"};
        unsigned scenarios = 0;
        require(decode_lobby_id("123e4567-e89b-12d3-a456-426614174000") == L"123e4567-e89b-12d3-a456-426614174000");
        require(decode_lobby_id("") == L"");
        require(decode_lobby_id(std::string("a\0b", 3)) == std::wstring(L"a\0b", 3));
        ++scenarios;
        require(decode_lobby_id("\xc2\x80\xdf\xbf\xe0\xa0\x80\xed\x9f\xbf\xee\x80\x80\xef\xbf\xbf")
            == L"\u0080\u07ff\u0800\ud7ff\ue000\uffff");
        require(decode_lobby_id("\xc3\xa4") == L"\u00e4");
        require(decode_lobby_id("\xc3\xa4") != decode_lobby_id("a\xcc\x88"));
        ++scenarios;
        for (auto unsupported : {"\x80", "\xc0\x80", "\xc1\xbf", "\xc2", "\xc2\x20", "\xe0\x80\x80",
                                 "\xe1\x80", "\xed\xa0\x80", "\xf0\x90\x80\x80", "\xf4\x8f\xbf\xbf",
                                 "\xf8\x88\x80\x80\x80", "\xff"}) {
            require(!decode_lobby_id(unsupported));
            ++scenarios;
        }
        // Synthetic x86 address space: foreign STL objects never belong to our CRT.
        std::array<unsigned char, 256> memory{};
        unsigned reads = 0;
        auto reader = [&](std::uint32_t address, void* out, std::size_t size) {
            ++reads;
            if (address > memory.size() || size > memory.size() - address) return false;
            std::memcpy(out, memory.data() + address, size);
            return true;
        };
        auto header = [&](std::uint32_t pointer, std::uint32_t length, std::uint32_t capacity) {
            std::array<std::uint32_t, 6> words{pointer, 0, 0, 0, length, capacity};
            std::memcpy(memory.data() + 16, words.data(), sizeof(words));
        };
        header(0, 7, 7);
        std::memcpy(memory.data() + 16, u"1234567", 14);
        require(read_native_string<char16_t>(16, reader, 32) == u"1234567");
        ++scenarios;
        header(64, 8, 8);
        std::memcpy(memory.data() + 64, u"12345678", 16);
        require(read_native_string<char16_t>(16, reader, 32) == u"12345678");
        ++scenarios;
        header(0, 15, 15);
        std::memcpy(memory.data() + 16, "123456789abcdef", 15);
        require(read_native_string<char>(16, reader, 32) == "123456789abcdef");
        header(64, 16, 16);
        std::memcpy(memory.data() + 64, "123456789abcdef0", 16);
        require(read_native_string<char>(16, reader, 32) == "123456789abcdef0");
        ++scenarios;
        for (auto invalid : {std::array<std::uint32_t, 3>{64, 8, 7},
                             {0, 8, 8}, {250, 8, 8}, {0xfffffff8u, 8, 8}, {64, 33, 33}}) {
            header(invalid[0], invalid[1], invalid[2]);
            require(!read_native_string<char16_t>(16, reader, 32));
            ++scenarios;
        }
        reads = 0;
        require(!read_native_string<char16_t>(0, reader, 32));
        require(!read_native_string<char16_t>(0xfffffff8u, reader, 32));
        require(reads == 0);
        require(!read_native_string<char16_t>(250, reader, 32));
        ++scenarios;
        header(64, 0, 16);
        require(read_native_string<char16_t>(16, reader, 32) == u"");
        ++scenarios;
        for (auto kind : {Kind::start, Kind::cancel}) {
            // Copies survive destruction of the original callback allocation.
            Lifecycle life;
            auto first = life.begin(a, kind);
            require(life.bind(10, first) && life.copy(10, 11));
            life.destroy(10);
            require(life.claim(11, a) == Delivery::accepted);
            require(life.claim(11, a) == Delivery::duplicate);
            require(life.claim(10, a) == Delivery::unknown);
            ++scenarios;
            // The same address and same lobby must not revive an old copy.
            for (unsigned boundary = 0; boundary != 4; ++boundary) {
                Lifecycle state;
                auto old = state.begin(a, kind);
                require(state.bind(10, old) && state.copy(10, 11));
                if (boundary == 0) state.leave_or_stop(a.service);
                if (boundary == 1) state.close_window(a.window);
                if (boundary == 2) state.leave_or_stop(a.service); // failed Leave also invalidates
                state.destroy(10);
                auto fresh = state.begin(a, kind == Kind::start ? Kind::cancel : Kind::start);
                require(state.bind(10, fresh));
                require(state.claim(11, a) == Delivery::stale);
                require(state.claim(10, a) == Delivery::accepted);
                ++scenarios;
            }
            // Each live identity field matters; returning to the old value cannot revive it.
            for (auto mismatch : {Context{9, 2, L"lobby-a"}, Context{1, 9, L"lobby-a"}, b}) {
                Lifecycle state;
                require(state.bind(10, state.begin(a, kind)));
                require(state.claim(10, mismatch) == Delivery::stale);
                require(state.claim(10, a) == Delivery::stale);
                ++scenarios;
            }
            // Completion may be synchronous, and its recipient may immediately start again.
            Lifecycle nested;
            require(nested.bind(10, nested.begin(a, kind)));
            require(nested.claim(10, a) == Delivery::accepted);
            require(nested.bind(11, nested.begin(b, kind)));
            nested.destroy(10);
            require(nested.claim(11, b) == Delivery::accepted);
            ++scenarios;
        }
        // A failed Leave retains native IDs, but must never revive this attempt.
        Lifecycle failed_leave;
        require(failed_leave.bind(10, failed_leave.begin(a, Kind::start)));
        failed_leave.leave_or_stop(a.service);
        require(failed_leave.copy(10, 11));
        require(failed_leave.claim(11, a) == Delivery::stale);
        failed_leave.destroy(10);
        require(failed_leave.claim(11, a) == Delivery::stale);
        ++scenarios;
        // Both native layers own callback copies of the same attempt. The outer
        // layer must check before writing its update flag, the inner consumes once.
        for (unsigned event = 0; event != 4; ++event) {
            Lifecycle layers;
            require(layers.bind(10, layers.begin(a, Kind::start)));
            require(layers.copy(10, 11));
            bool updating = true;
            unsigned game_calls = 0;
            if (event == 1) layers.leave_or_stop(a.service);
            if (event == 2) require(layers.bind(12, layers.begin(a, Kind::cancel)));
            if (layers.inspect(11, a) == Delivery::accepted) {
                updating = false;
                // A changed generation between stages must still reject delivery.
                if (event == 3) layers.leave_or_stop(a.service);
                if (layers.claim(10, a) == Delivery::accepted) ++game_calls;
            }
            require(updating == (event == 1 || event == 2));
            require(game_calls == (event == 0 ? 1u : 0u));
            if (event == 0) require(layers.inspect(11, a) == Delivery::duplicate);
            if (event == 2) require(layers.claim(12, a) == Delivery::accepted);
            ++scenarios;
        }
        // Mirror the audited ownership chain: local service completion, outer
        // lock completion, dispatcher copy plus its separately cloned inner callback.
        for (auto kind : {Kind::start, Kind::cancel}) {
            for (unsigned boundary = 0; boundary != 4; ++boundary) {
                Lifecycle ownership;
                require(ownership.bind(10, ownership.begin(a, kind)));
                require(ownership.copy(10, 20)); // inner function stored by local outer
                require(ownership.copy(20, 30)); // associate local outer with its inner
                if (boundary == 1) ownership.leave_or_stop(a.service);
                require(ownership.copy(20, 21)); // native outer Copy first clones its inner
                require(ownership.copy(30, 31)); // publish successful outer Copy afterward
                ownership.destroy(20); // local outer destructor first destroys its inner
                ownership.destroy(30);
                ownership.destroy(10);
                if (boundary == 2) ownership.close_window(a.window);
                if (boundary == 3) require(ownership.bind(40, ownership.begin(a, kind)));
                auto expected = boundary ? Delivery::stale : Delivery::accepted;
                require(ownership.inspect(31, a) == expected);
                require(ownership.claim(21, a) == expected);
                ownership.destroy(21);
                ownership.destroy(31);
                if (boundary == 3) require(ownership.claim(40, a) == Delivery::accepted);
                ++scenarios;
            }
        }
        Lifecycle one, two;
        for (auto kind : {Kind::start, Kind::cancel}) {
            Lifecycle targeted_leave;
            require(targeted_leave.bind(10, targeted_leave.begin(a, kind)));
            require(targeted_leave.bind(11, targeted_leave.begin(b, kind)));
            targeted_leave.leave_lobby(a.service, a.lobby);
            targeted_leave.leave_lobby(99, b.lobby);
            targeted_leave.leave_lobby(b.service, L"");
            require(targeted_leave.inspect(11, b) == Delivery::accepted);
            require(targeted_leave.claim(10, a) == Delivery::stale);
            require(targeted_leave.claim(11, b) == Delivery::accepted);
            ++scenarios;

            Lifecycle matching_leave;
            require(matching_leave.bind(10, matching_leave.begin(a, kind)));
            require(matching_leave.copy(10, 11));
            matching_leave.leave_lobby(a.service, a.lobby);
            // Immediate Leave failure retains the native ID, but not the old ticket.
            require(matching_leave.inspect(11, a) == Delivery::stale);
            require(matching_leave.claim(10, a) == Delivery::stale);
            require(matching_leave.bind(12, matching_leave.begin(a, kind)));
            matching_leave.destroy(10);
            matching_leave.destroy(11);
            require(matching_leave.claim(12, a) == Delivery::accepted);
            ++scenarios;
        }
        auto ticket = one.begin(a, Kind::start);
        require(!two.bind(10, ticket));
        require(!one.begin(Context{}, Kind::start));
        require(one.bind(10, ticket));
        require(!one.bind(10, ticket) && !one.copy(10, 10) && !one.copy(999, 12));
        one.leave_or_stop(99);
        one.close_window(99);
        require(one.claim(10, a) == Delivery::accepted);
        ++scenarios;
        // Independent service state must not be invalidated by another service's Leave.
        Lifecycle services;
        Context other{7, 8, L"other"};
        require(services.bind(10, services.begin(a, Kind::start)));
        require(services.bind(11, services.begin(other, Kind::cancel)));
        services.leave_or_stop(a.service);
        require(services.claim(10, a) == Delivery::stale);
        require(services.claim(11, other) == Delivery::accepted);
        ++scenarios;
        bool rejected = false;
        std::thread worker([&] {
            try { one.leave_or_stop(1); }
            catch (const std::logic_error&) { rejected = true; }
        });
        worker.join();
        require(rejected);
        ++scenarios;
        // Loader-thread construction and early notifications must not bind ownership.
        ThreadBound bound;
        require(bound.leave_or_stop(a.service) && bound.close_window(a.window));
        require(bound.inspect(10, a) == Delivery::unknown);
        require(bound.copy(10, 11) == false);
        bool worker_ok = false;
        std::thread game([&] {
            worker_ok = bound.start(10, a, Kind::start)
                && bound.copy(10, 11).value_or(false)
                && bound.destroy(10)
                && bound.inspect(11, a) == Delivery::accepted
                && bound.claim(11, a) == Delivery::accepted
                && bound.start(12, b, Kind::cancel)
                && bound.leave_lobby(a.service, a.lobby)
                && bound.inspect(12, b) == Delivery::accepted
                && bound.close_window(b.window)
                && bound.claim(12, b) == Delivery::stale;
        });
        game.join();
        require(worker_ok && bound.healthy());
        ++scenarios;
        // Wrong-thread failure is sticky and must not masquerade as a stale result.
        require(!bound.inspect(11, a).has_value());
        require(!bound.healthy());
        require(!bound.claim(11, a).has_value());
        require(!bound.start(13, a, Kind::start));
        ++scenarios;
        ThreadBound invalid;
        require(!invalid.start(0, a, Kind::start));
        require(!invalid.healthy() && !invalid.copy(0, 1).has_value());
        ++scenarios;
        std::cout << "PASS " << scenarios << " source-level lifecycle scenarios; no native game code executed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
