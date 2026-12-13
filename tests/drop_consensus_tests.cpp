// Tests for multiplayer_drop_decision and multiplayer_drop_quorum.
// Without arguments: decision choice and quorum rule, including the D5 scenario where two PCs receive the
// same decisions in a different order (vanilla applies the first one received). With the supported
// riseofnations.exe: hook sites, continuations, referenced globals and the DropPacket action write in the
// unrelocated original bytes, plus install and rollback on a private copy. No game code is executed.
#include "fixes/multiplayer_drop_consensus/module.hpp"
#include <windows.h>
#include "relocate_image.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using byte = unsigned char;
using rf::multiplayer_drop_consensus::Decision;
using rf::multiplayer_drop_consensus::chosen_option;
using rf::multiplayer_drop_consensus::quorum_reached;
void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }

void logic() {
    check(chosen_option({}) == -1, "no decision");
    const std::vector<Decision> a{{3, 0, false}, {1, 3, false}, {5, 1, false}};
    check(chosen_option(a) == 3, "lowest player slot wins");
    // D5: PC A receives its own decision first (option 0), PC B its own (option 3).
    std::vector<Decision> on_a{{2, 0, false}, {1, 3, false}}, on_b{{1, 3, false}, {2, 0, false}};
    check(on_a.front().option != on_b.front().option, "vanilla: first received differs");
    check(chosen_option(on_a) == chosen_option(on_b), "fixed: same option on both PCs");
    check(chosen_option(std::vector<Decision>{{0, 1, true}, {4, 2, false}}) == 2, "player beats observer");
    check(chosen_option(std::vector<Decision>{{6, 1, true}, {0, 5, true}}) == 5, "only observers: lowest slot");
    check(chosen_option(std::vector<Decision>{{0, -1, false}, {2, 3, false}}) == 3, "negative option ignored");
    check(chosen_option(std::vector<Decision>{{1, 3, false}, {1, 3, false}}) == 3, "duplicates");

    // Quorum: flags[x] bit s = slot s flagged x; present players as a bit mask; self never counts.
    using F = std::array<std::uint8_t, 8>;
    const auto with = [](int target, std::uint8_t bits, F f = {}) { f[target] = bits; return f; };
    check(quorum_reached({with(2, 0b0001), 2, 1, 0b0111}), "3 players: A flagged X, X did not flag A");
    check(!quorum_reached({with(2, 0b0000), 2, 1, 0b0111}), "nobody flagged");
    check(!quorum_reached({with(2, 0b0010), 2, 1, 0b0111}), "own bit does not count");
    check(!quorum_reached({with(3, 0b0001), 3, 1, 0b1111}), "4 players: 1 of 3 is no quorum");
    check(quorum_reached({with(3, 0b0101), 3, 1, 0b1111}), "4 players: 2 of 3");
    check(!quorum_reached({with(3, 0b1000), 3, 1, 0b1111}), "target's own bit does not count");
    check(!quorum_reached({with(2, 0b0001), 2, 1, 0b0110}), "flag from an absent slot does not count");
    // Review finding: A(0)-X(2) link lost, both flag each other; B(1) must drop only one of them.
    const F mutual = with(0, 0b0100, with(2, 0b0001));
    check(quorum_reached({mutual, 2, 1, 0b0111}) && !quorum_reached({mutual, 0, 1, 0b0111}), "mutual pair: only the higher slot");
    // 1v1 plus observer O(1): the observer never takes over a drop.
    const F duel = with(0, 0b0100, with(2, 0b0001));
    check(!quorum_reached({duel, 2, 1, 0b0101}) && !quorum_reached({duel, 0, 1, 0b0101}), "observer does not decide");
    // 4 players: X(2) flagged by A (mutual pair, X is the higher slot) and by an uninvolved C(3).
    const F four = with(0, 0b0100, with(2, 0b0001 | 0b1000));
    check(quorum_reached({four, 2, 1, 0b1111}), "4 players: X(2) flagged by A (mutual) and C");
    std::cout << "PASS drop consensus logic: decision choice, order independence, observers, quorum\n";
}

bool bytes(const byte* base, std::uint32_t rva, std::initializer_list<byte> expected) {
    return std::memcmp(base + rva, std::data(expected), expected.size()) == 0;
}

std::vector<byte> image_from_file(const std::filesystem::path& exe) {
    std::vector<byte> file;
    {
        auto handle = CreateFileW(exe.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        check(handle != INVALID_HANDLE_VALUE, "open EXE");
        LARGE_INTEGER size{};
        GetFileSizeEx(handle, &size);
        file.resize(static_cast<std::size_t>(size.QuadPart));
        DWORD read = 0;
        const bool ok = ReadFile(handle, file.data(), static_cast<DWORD>(file.size()), &read, nullptr) && read == file.size();
        CloseHandle(handle);
        check(ok, "read EXE");
    }
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data());
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(file.data() + dos->e_lfanew);
    check(nt->OptionalHeader.ImageBase == 0x400000, "preferred image base");
    std::vector<byte> layout(nt->OptionalHeader.SizeOfImage);
    std::memcpy(layout.data(), file.data(), nt->OptionalHeader.SizeOfHeaders);
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        const auto size = std::min(section->SizeOfRawData, section->Misc.VirtualSize ? section->Misc.VirtualSize : section->SizeOfRawData);
        std::memcpy(layout.data() + section->VirtualAddress, file.data() + section->PointerToRawData, size);
    }
    return layout;
}

void binary(const std::filesystem::path& exe) {
    namespace dc = rf::multiplayer_drop_consensus;
    check(dc::check(rf::inspect_binary(exe)).status == rf::Status::ok, "supported EXE");
    const auto layout = image_from_file(exe);
    const auto* x = layout.data();
    // Decision receive: sender NetPlayer in EAX, message in ESI, then the native call and return 1.
    check(bytes(x, 0x551131, {0x56, 0xe8, 0x49, 0x7c, 0x00, 0x00}) && bytes(x, 0x551137, {0xb8, 0x01, 0x00, 0x00, 0x00}), "decision receive");
    check(bytes(x, 0x558e6b, {0x0f, 0xbe, 0x47, 0x01}) && bytes(x, 0x558ea8, {0x89, 0x54, 0x88, 0x08}), "option byte [msg+1] becomes DropPacket+8");
    check(bytes(x, 0x559cf2, {0xe8, 0xd9, 0x05, 0xfe, 0xff}) && bytes(x, 0x559cf7, {0x8b, 0x0d, 0x1c, 0xe4, 0xea, 0x00}), "apply after the second SyncPoint");
    check(bytes(x, 0x559d1a, {0x39, 0x30}) && bytes(x, 0x559d55, {0x8b, 0x75, 0xe4}), "ESI holds the need_sync slot");
    check(bytes(x, 0x559d7f, {0xeb, 0x06}) && bytes(x, 0x559d87, {0x33, 0xf6, 0x85, 0xc9, 0x0f, 0x8e, 0x95, 0x00, 0x00, 0x00}), "round end after the loop");
    check(bytes(x, 0x559e62, {0x75, 0x44}) && bytes(x, 0x559ea8, {0xe8, 0x73, 0xeb, 0xff, 0xff}), "quorum pump in process_time_outs");
    check(bytes(x, 0x559e64, {0xb9, 0xb0, 0xe3, 0xea, 0x00}), "drop_control at 0xeae3b0");
    check(bytes(x, 0x5591a9, {0x8b, 0x0d, 0x10, 0x62, 0xc0, 0x00, 0xb8, 0x01, 0x00, 0x00, 0x00, 0x8b, 0x89, 0xa0, 0x02, 0x00, 0x00}), "console play");
    check(bytes(x, 0x5591bc, {0x84, 0x86, 0xd8, 0xe3, 0xea, 0x00}), "drop_flags at 0xeae3d8");
    check(bytes(x, 0x559185, {0xa1, 0xec, 0x61, 0xc0, 0x00, 0x33, 0xf6, 0x05, 0xc0, 0x00, 0x00, 0x00}), "slot NetPlayer");
    check(bytes(x, 0x559e6e, {0x8b, 0x0d, 0xc8, 0x35, 0xe3, 0x00}), "netsys pointer");
    check(bytes(x, 0x559110, {0x55, 0x8b, 0xec}), "on_player_timed_out entry");
    auto* copy = static_cast<byte*>(VirtualAlloc(nullptr, layout.size(), MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    check(copy != nullptr, "copy image");
    std::memcpy(copy, x, layout.size());
    // Load away from the preferred base, as ASLR does in the game: absolute operands change.
    test_image::relocate(copy);
    check(!bytes(copy, 0x559cf7, {0x8b, 0x0d, 0x1c, 0xe4, 0xea, 0x00}), "copy relocated away from 0x400000");
    rf::HookManager manager(copy, layout.size());
    const auto decision = dc::decision_hooks_at(reinterpret_cast<std::uintptr_t>(copy));
    const auto quorum = dc::quorum_hooks_at(reinterpret_cast<std::uintptr_t>(copy));
    manager.install("drop_decision", decision);
    manager.install("drop_quorum", quorum);
    manager.remove("drop_quorum");
    manager.remove("drop_decision");
    for (const auto* set : {&decision, &quorum})
        for (const auto& hook : *set)
            check(std::memcmp(copy + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "restored " + hook.name);
    check(manager.count() == 0, "all hooks removed");
    VirtualFree(copy, 0, MEM_RELEASE);
    std::cout << "PASS original EXE: sites, continuations, globals, action write, install and rollback\n";
}
}

int main(int argc, char** argv) {
    try {
        logic();
        if (argc == 2) binary(std::filesystem::canonical(argv[1]));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
