// Tests for multiplayer_oos_donor.
// Without arguments: the donor selection and a model of the native vote (from the EE 2024
// disassembly of CommandManager::recover_from_oos, 0x53ea52-0x53eb51) in the reported scenarios.
// With the supported riseofnations.exe: verifies hook, continuation and the referenced constants in
// the original image and installs and removes the hook on a private copy. No game code is executed.
#include "fixes/multiplayer_oos_donor/module.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using rf::multiplayer_oos_donor::VoteInput;
using rf::multiplayer_oos_donor::select_donor;

void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }

// Model of the native vote: the first num_players entries of the compact NetLib list vote, but
// their list position is used as a game slot; each voter counts equal checksums over all 8 slots.
int native_vote(int num_players, const std::array<std::uint32_t, 8>& checksums) {
    if (num_players <= 2) return -1; // host path
    std::array<unsigned, 8> votes{};
    for (int i = 0; i < 8; ++i) {
        if (i >= num_players) continue;   // players[i] is null beyond the compact count
        for (int t = 0; t < 8; ++t) votes[i] += checksums[i] == checksums[t];
    }
    int best = 0;
    for (int i = 1; i < 8; ++i) if (votes[i] > votes[best]) best = i; // cmova: lowest slot wins ties
    return best;
}

struct Scenario {
    const char* name;
    std::array<int, 8> slot_human;          // 1 = present human with NetPlayer, 0 = AI/empty/dropped
    std::array<std::uint32_t, 8> checksums; // received this turn
    int host_slot;
    int expected_fixed_slot;                // -1 = host
    bool vanilla_picks_missing_player;
};

void run_scenarios() {
    std::array<int, 8> objects{};          // stand-ins for NetPlayer objects
    const Scenario scenarios[]{
        {"3 humans in slots 0,1,3, AI in slot 2, slot 3 diverged", {1, 1, 0, 1, 0, 0, 0, 0}, {7, 7, 0, 9, 0, 0, 0, 0}, 0, 0, true},
        {"4 humans, slot 1 dropped earlier, slot 3 diverged", {1, 0, 1, 1, 0, 0, 0, 0}, {5, 0, 5, 6, 0, 0, 0, 0}, 0, 0, true},
        {"3 contiguous humans, slot 0 diverged", {1, 1, 1, 0, 0, 0, 0, 0}, {4, 8, 8, 0, 0, 0, 0, 0}, 0, 1, false},
        {"4 contiguous humans, 2:2 tie", {1, 1, 1, 1, 0, 0, 0, 0}, {3, 4, 3, 4, 0, 0, 0, 0}, 1, 0, false},
        {"3 humans, host in slot 2 diverged", {1, 1, 1, 0, 0, 0, 0, 0}, {6, 6, 2, 0, 0, 0, 0, 0}, 2, 0, false},
        {"3 humans, no checksum received", {1, 1, 1, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}, 2, -1, false},
        {"8 humans, majority of five", {1, 1, 1, 1, 1, 1, 1, 1}, {1, 2, 2, 1, 2, 2, 3, 2}, 0, 1, false},
    };
    for (const auto& s : scenarios) {
        VoteInput input;
        std::vector<const void*> live;
        for (int i = 0; i < 8; ++i)
            if (s.slot_human[i]) { input.slot_players[i] = &objects[i]; live.push_back(&objects[i]); }
        input.live = live;
        input.checksums = s.checksums;
        input.host = &objects[s.host_slot];
        const void* expected = s.expected_fixed_slot < 0 ? input.host : &objects[s.expected_fixed_slot];
        check(select_donor(input) == expected, std::string(s.name) + ": fixed donor");
        const int vanilla = native_vote(static_cast<int>(live.size()), s.checksums);
        check((vanilla >= 0 && !s.slot_human[vanilla]) == s.vanilla_picks_missing_player,
              std::string(s.name) + ": vanilla model");
    }
    // Two players keep the native host rule; a missing host falls back to the lowest present slot.
    VoteInput two;
    std::array<const void*, 2> live{&objects[0], &objects[1]};
    two.slot_players[0] = &objects[0]; two.slot_players[1] = &objects[1];
    two.live = live;
    two.host = &objects[1];
    check(select_donor(two) == &objects[1], "two players: host");
    two.host = nullptr;
    check(select_donor(two) == &objects[0], "two players without host: lowest slot");
    // A stale slot pointer that is no longer in the live list must never be returned.
    VoteInput stale;
    std::array<const void*, 1> only{&objects[0]};
    stale.slot_players[0] = &objects[0]; stale.slot_players[1] = &objects[5];
    stale.checksums = {1, 2, 2, 2, 0, 0, 0, 0};
    stale.live = only;
    check(select_donor(stale) == &objects[0], "stale slot ignored while a live slot exists");
    VoteInput empty;
    check(select_donor(empty) == nullptr, "nothing known");
    // Without live players the choice must not depend on the per-PC list order.
    VoteInput unordered;
    unordered.slot_players[3] = &objects[3]; unordered.slot_players[5] = &objects[5];
    check(select_donor(unordered) == &objects[3], "lowest occupied slot without live list");
    std::cout << "PASS donor selection: " << std::size(scenarios) << " scenarios with native vote model, host and stale cases\n";
}

const unsigned char* at(const unsigned char* image, std::uint32_t rva) { return image + rva; }
bool bytes(const unsigned char* image, std::uint32_t rva, std::initializer_list<unsigned char> expected) {
    return std::memcmp(at(image, rva), std::data(expected), expected.size()) == 0;
}
// Absolute operand at rva that refers to preferred VA `va`; the image below is not relocated.
bool absolute(const unsigned char* image, std::uint32_t rva, std::uint32_t va) {
    std::uint32_t value;
    std::memcpy(&value, at(image, rva), sizeof value);
    return value == va;
}

// Unrelocated image layout built from the file: headers and sections at their RVAs.
std::vector<unsigned char> image_from_file(const std::filesystem::path& exe) {
    std::vector<unsigned char> file;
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
    check(dos->e_magic == IMAGE_DOS_SIGNATURE && nt->Signature == IMAGE_NT_SIGNATURE, "PE headers");
    check(nt->OptionalHeader.ImageBase == 0x400000, "preferred image base");
    std::vector<unsigned char> image(nt->OptionalHeader.SizeOfImage);
    std::memcpy(image.data(), file.data(), nt->OptionalHeader.SizeOfHeaders);
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        const auto size = std::min(section->SizeOfRawData, section->Misc.VirtualSize ? section->Misc.VirtualSize : section->SizeOfRawData);
        check(section->PointerToRawData + size <= file.size() && section->VirtualAddress + size <= image.size(), "section bounds");
        std::memcpy(image.data() + section->VirtualAddress, file.data() + section->PointerToRawData, size);
    }
    return image;
}

void run_binary(const std::filesystem::path& exe) {
    const auto identity = rf::inspect_binary(exe);
    check(rf::multiplayer_oos_donor::check(identity).status == rf::Status::ok, "supported EXE identity");
    auto wrong = identity; wrong.age = 2;
    check(rf::multiplayer_oos_donor::check(wrong).status == rf::Status::unsupported_build, "age mismatch refused");
    const auto layout = image_from_file(exe);
    const auto* image = layout.data();
    const auto hooks = rf::multiplayer_oos_donor::hooks_at(reinterpret_cast<std::uintptr_t>(image));
    check(hooks.size() == 1 && bytes(image, hooks[0].rva, {0x83, 0x7a, 0x04, 0x02, 0x8b, 0x72, 0x2c}), "hook site bytes");
    check(bytes(image, 0x53ea47, {0x8b, 0x15}) && absolute(image, 0x53ea49, 0xe335c8), "EDX = netsys before the hook");
    check(bytes(image, 0x53ea4d, {0xbf, 0x04, 0x00, 0x00, 0x00}), "EDI = 4 before the hook");
    check(bytes(image, 0x53ea59, {0x0f, 0x8e, 0x3c, 0x01, 0x00, 0x00}), "native host path jumps to 0x53eb9b");
    check(bytes(image, 0x53ea85, {0x8b, 0x0c, 0x85}) && absolute(image, 0x53ea88, 0xcbee90), "checksums array 0x8bee90");
    check(bytes(image, 0x53eb93, {0xff, 0x90, 0x90, 0x00, 0x00, 0x00, 0x8b, 0xf0}), "native vote ends in ESI");
    check(bytes(image, 0x53eb9b, {0x8d, 0x45, 0xa4, 0x8b, 0xce, 0x50, 0xe8}), "continuation passes ESI to get_name");
    check(bytes(image, 0x559185, {0xa1}) && absolute(image, 0x559186, 0xc061ec)
          && bytes(image, 0x55918a, {0x33, 0xf6, 0x05, 0xc0, 0x00, 0x00, 0x00}),
          "GameAccess::game and GameInfo::player[0].net_player");
    check(bytes(image, 0x559196, {0x05, 0x8c, 0x00, 0x00, 0x00}), "GameInfo player stride");
    // Install and roll back on a private executable copy.
    const auto size = layout.size();
    auto* copy = static_cast<unsigned char*>(VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    check(copy != nullptr, "copy image");
    std::memcpy(copy, image, size);
    rf::HookManager manager(copy, size);
    const auto copy_hooks = rf::multiplayer_oos_donor::hooks_at(reinterpret_cast<std::uintptr_t>(copy));
    manager.install("oos_donor", copy_hooks);
    check(!bytes(copy, 0x53ea52, {0x83, 0x7a, 0x04, 0x02, 0x8b, 0x72, 0x2c}), "hook installed");
    manager.remove("oos_donor");
    check(bytes(copy, 0x53ea52, {0x83, 0x7a, 0x04, 0x02, 0x8b, 0x72, 0x2c}) && manager.count() == 0, "hook removed");
    VirtualFree(copy, 0, MEM_RELEASE);
    std::cout << "PASS original EXE: hook site, continuation, constants, install and rollback; no game code run\n";
}
}

int main(int argc, char** argv) {
    try {
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        run_scenarios();
        if (argc == 2) run_binary(std::filesystem::canonical(argv[1]));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
