// Tests for multiplayer_vote_timer, multiplayer_script_seed, multiplayer_rng_checksum and
// multiplayer_rejoin_chain. Without arguments: the decision logic. With the supported
// riseofnations.exe and CrossplayProxy.dll: hook sites, continuations and referenced globals in the
// unrelocated original images, plus install and rollback on private copies. No game code is executed.
#include "fixes/multiplayer_vote_timer/module.hpp"
#include "fixes/multiplayer_script_seed/module.hpp"
#include "fixes/multiplayer_rng_checksum/module.hpp"
#include "fixes/multiplayer_rejoin_chain/module.hpp"
#include <windows.h>
#include "relocate_image.hpp"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using byte = unsigned char;
void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }

std::int64_t tick{};
std::int64_t* __cdecl read_clock(std::int64_t* out) { *out = tick; return out; }

void chain_callbacks() {
    // Bind only the clock. No proxy code is loaded or invoked.
    const auto base = reinterpret_cast<std::uintptr_t>(read_clock) - 0x129c0;
    const auto hooks = rf::multiplayer_rejoin_chain::hooks_at(base);
    safetyhook::Context c{};
    const auto fire = [&](unsigned site) {
        c.eip = 0;
        for (const auto& h : hooks) if (h.rva == site) {
            reinterpret_cast<safetyhook::MidHookFn>(h.destination)(c);
            return c.eip;
        }
        throw std::runtime_error("missing rejoin hook");
    };
    byte service[0x740]{};
    const auto address = reinterpret_cast<std::uintptr_t>(service);
    const std::uintptr_t task[]{0,address};
    constexpr std::int64_t second = 1000000000, limit = 60 * second;
    service[0x208] = service[0x288] = 1;
    std::memcpy(service + 0x278, &limit, 8);
    c.esi = address;
    c.edi = reinterpret_cast<std::uintptr_t>(task);
    check(!fire(0x23638), "first loss reaches native timestamp");
    tick = limit - 1;
    check(!fire(0x23335), "on-time submission");
    tick = limit;
    const auto expiry = fire(0x23335);
    check(expiry && expiry != base + 0x23348, "deadline enters native expiry adapter");
    tick += 5 * second;
    check(fire(0x23335) == expiry && fire(0x23638) == base + 0x23664, "late retry cannot reset deadline");
    std::int64_t times[]{limit,limit};
    c.ebp = reinterpret_cast<std::uintptr_t>(times) + 0x38;
    check(fire(0x1fb89) == base + 0x1facb, "exact equality takes timeout path");
    --times[1];
    check(!fire(0x1fb89), "earlier scheduling remains native");
    c.edi = address;
    check(!fire(0x1fcb2) && !fire(0x23638), "late success reaches native flush and clears ownership");
    c.ecx = address + 0x208;
    fire(0x203ba);
    c.edi = reinterpret_cast<std::uintptr_t>(task);
    check(fire(0x23335) == base + 0x23348, "obsolete retry only destroys its own callable");
    check(!fire(0x23638) && !fire(0x14d8e) && !fire(0x23638), "stop permits new loss");
}
void logic() {
    chain_callbacks();
    namespace vt = rf::multiplayer_vote_timer;
    // Vanilla: "now > start + 90000 || start + 90000 - now == 0" with 32-bit wrap.
    const auto vanilla = [](std::uint32_t now, std::uint32_t start) { return now > start + 90000u || start + 90000u - now == 0; };
    const std::uint32_t late = 0xffffffffu - 1000;              // vote started 1 s before rollover
    check(vanilla(late + 10, late) && !vt::expired(late + 10, late), "start before rollover: vanilla expires at once, fix not");
    check(!vt::expired(late + 89999, late) && vt::expired(late + 90000, late), "fix expires after exactly 90 s across the rollover");
    check(vt::remaining(late + 30000, late) == 60000 && vt::remaining(late + 90000, late) == 0, "remaining time");
    check(vanilla(190000, 100000) == vt::expired(190000, 100000) && vanilla(189999, 100000) == vt::expired(189999, 100000), "same as vanilla without rollover");

    namespace ss = rf::multiplayer_script_seed;
    check(ss::next_seed(12345) == ss::next_seed(12345) && ss::next_seed(12345) != 12345, "deterministic, changes the seed");

    namespace rc = rf::multiplayer_rng_checksum;
    check(rc::combined_total(1000, 7) != rc::combined_total(1000, 8), "RNG difference changes the total");
    check(rc::combined_total(1000, 7) == rc::combined_total(1000, 7), "same input, same total");
    for (std::uint32_t seed : {0u, 1u, 0x12345678u})
        check(rc::combined_total(((seed << 13) | (seed >> 19)) ^ 0x9e3779b9u, seed) != 0, "total never 0 (0 means no checksum)");

    namespace rj = rf::multiplayer_rejoin_chain;
    constexpr std::int64_t s = 1'000'000'000, window = 60 * s;
    rj::Outage outage;
    const rj::Connection first{1,2,3,4};
    check(outage.begin(first), "first loss");
    check(rj::can_start(0, window, 55*s), "scheduled before deadline");
    check(rj::can_start(0, window, window-1000000), "59,999 ms");
    check(!rj::can_start(0, window, window), "60,000 ms");
    check(!rj::can_start(0, window, window+1000000), "60,001 ms");
    check(!rj::can_start(0, window, 65*s), "queued at 55 s, dispatched at 65 s");
    check(!outage.begin(first), "late failure cannot restart window");
    outage.reset(99);
    check(!outage.begin(first), "unrelated reset");
    outage.reset(first.service);
    check(outage.begin(first), "success or reset allows next outage even with identical addresses");
    check(outage.begin({1,2,5,4}), "new client control block");
    check(outage.begin({1,2,5,6}), "new lobby");
    std::cout << "PASS follow-up logic: vote timer, script seed, RNG checksum, rejoin chain\n";
}

bool bytes(const byte* base, std::uint32_t rva, std::initializer_list<byte> expected) {
    return std::memcmp(base + rva, std::data(expected), expected.size()) == 0;
}

std::vector<byte> image_from_file(const std::filesystem::path& path, std::uint32_t image_base) {
    std::vector<byte> file;
    {
        auto handle = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        check(handle != INVALID_HANDLE_VALUE, "open image");
        LARGE_INTEGER size{};
        GetFileSizeEx(handle, &size);
        file.resize(static_cast<std::size_t>(size.QuadPart));
        DWORD read = 0;
        const bool ok = ReadFile(handle, file.data(), static_cast<DWORD>(file.size()), &read, nullptr) && read == file.size();
        CloseHandle(handle);
        check(ok, "read image");
    }
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data());
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(file.data() + dos->e_lfanew);
    check(nt->OptionalHeader.ImageBase == image_base, "preferred image base");
    std::vector<byte> layout(nt->OptionalHeader.SizeOfImage);
    std::memcpy(layout.data(), file.data(), nt->OptionalHeader.SizeOfHeaders);
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        const auto size = std::min(section->SizeOfRawData, section->Misc.VirtualSize ? section->Misc.VirtualSize : section->SizeOfRawData);
        std::memcpy(layout.data() + section->VirtualAddress, file.data() + section->PointerToRawData, size);
    }
    return layout;
}

template<class Install>
void install_and_remove(const std::vector<byte>& layout, Install hooks_at, const char* name) {
    auto* copy = static_cast<byte*>(VirtualAlloc(nullptr, layout.size(), MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    check(copy != nullptr, "copy image");
    std::memcpy(copy, layout.data(), layout.size());
    // Load away from the preferred base, as ASLR does in the game: absolute operands change.
    test_image::relocate(copy);
    check(reinterpret_cast<std::uintptr_t>(copy) != 0x400000 && reinterpret_cast<std::uintptr_t>(copy) != 0x10000000, "copy away from the preferred base");
    rf::HookManager manager(copy, layout.size());
    const auto hooks = hooks_at(reinterpret_cast<std::uintptr_t>(copy));
    manager.install(name, hooks);
    manager.remove(name);
    for (const auto& hook : hooks)
        check(std::memcmp(copy + hook.rva, hook.expected.data(), hook.expected.size()) == 0, std::string("restored ") + hook.name);
    check(manager.count() == 0, "hooks removed");
    VirtualFree(copy, 0, MEM_RELEASE);
}

void binaries(const std::filesystem::path& exe, const std::filesystem::path& proxy) {
    const auto x = image_from_file(exe, 0x400000);
    // Vote timer: comparisons, continuations and the start store.
    check(bytes(x.data(), 0x558a45, {0x0f, 0x84, 0xec, 0x00, 0x00, 0x00}) && bytes(x.data(), 0x558a4b, {0x8b, 0x35, 0x60, 0x54, 0xac, 0x00, 0xff, 0xd6}), "check_vote_time_out site");
    check(bytes(x.data(), 0x558a61, {0x77, 0x16}) && bytes(x.data(), 0x558a73, {0x0f, 0x85, 0xbe, 0x00, 0x00, 0x00}), "expired -> 0x558a79, running -> 0x558b37");
    check(bytes(x.data(), 0x558a79, {0x8b, 0x35, 0xec, 0x61, 0xc0, 0x00}) && bytes(x.data(), 0x558b37, {0x5f, 0x5e, 0x5b}), "check continuations");
    check(bytes(x.data(), 0x558bdd, {0xff, 0x15, 0x60, 0x54, 0xac, 0x00}) && bytes(x.data(), 0x558c09, {0xb8, 0x01}) && bytes(x.data(), 0x558c12, {0x33, 0xc0}), "is_vote_timed_out");
    check(bytes(x.data(), 0x558b9c, {0xff, 0x15, 0x60, 0x54, 0xac, 0x00}) && bytes(x.data(), 0x558b99, {0x33, 0xc0, 0xc3}) && bytes(x.data(), 0x558bc6, {0xc3}), "get_vote_time_remaining");
    check(bytes(x.data(), 0x558c9c, {0xff, 0x15, 0x60, 0x54, 0xac, 0x00, 0xa3, 0xd4, 0xe3, 0xea, 0x00}), "vote start store");
    install_and_remove(x, rf::multiplayer_vote_timer::hooks_at, "vote_timer");
    // Script seed.
    check(bytes(x.data(), 0x5e190a, {0x79, 0x12, 0xff, 0x15, 0x60, 0x54, 0xac, 0x00, 0x8b, 0x0d, 0x84, 0x61, 0xc0, 0x00, 0x89, 0x01}), "rand_seed time path");
    install_and_remove(x, rf::multiplayer_script_seed::hooks_at, "script_seed");
    // RNG checksum: total written at EBP-0x33 just before the hook, command buffer EBP-0x70 size 0x41.
    check(bytes(x.data(), 0x5409f2, {0x89, 0x45, 0xcd, 0x8d, 0x45, 0x90, 0x6a, 0x41, 0x50, 0xe8}), "checksum total and add_command");
    check(bytes(x.data(), 0x540795, {0xc6, 0x45, 0x90, 0x39}), "checksum command 0x39 at EBP-0x70");
    install_and_remove(x, rf::multiplayer_rng_checksum::hooks_at, "rng_checksum");
    // Rejoin chain in the proxy.
    const auto p = image_from_file(proxy, 0x10000000);
    check(bytes(p.data(), 0x23638, {0x8d, 0x44, 0x24, 0x08, 0x50, 0xe8}), "lambda_5 rejoin path");
    check(bytes(p.data(), 0x2364c, {0x89, 0x96, 0x80, 0x02, 0x00, 0x00}) && bytes(p.data(), 0x23658, {0xc6, 0x86, 0x88, 0x02, 0x00, 0x00, 0x01}), "loss time and flag offsets");
    check(bytes(p.data(), 0x23664, {0x5e, 0x8b, 0x4c, 0x24, 0x10}), "continuation pop esi");
    install_and_remove(p, rf::multiplayer_rejoin_chain::hooks_at, "rejoin_chain");
    std::cout << "PASS original EXE and proxy: sites, continuations, globals, install and rollback\n";
}
}

int main(int argc, char** argv) {
    try {
        logic();
        if (argc == 3) binaries(std::filesystem::canonical(argv[1]), std::filesystem::canonical(argv[2]));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
