// Test for multiplayer_city_gather against the unrelocated bytes of the supported riseofnations.exe:
// the local-only feedback branch of Group::action_city_gather, the skipped clear_gather call, the
// continuation, the all-peer clear in the loop, and install and rollback on a private copy.
#include "fixes/multiplayer_city_gather/module.hpp"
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
}

int main(int argc, char** argv) {
    try {
        check(argc == 2, "usage: RoNFixesCityGatherTests <riseofnations.exe>");
        const auto exe = std::filesystem::canonical(argv[1]);
        check(rf::multiplayer_city_gather::check(rf::inspect_binary(exe)).status == rf::Status::ok, "supported EXE");
        const auto layout = image_from_file(exe);
        const auto* x = layout.data();
        check(bytes(x, 0x301900, {0xe8, 0x7b, 0x18, 0xf2, 0xff}), "loop clears qualifying cities on all peers");
        check(bytes(x, 0x301abe, {0xa1, 0x10, 0x62, 0xc0, 0x00, 0x0f, 0xb6, 0x57, 0x4a, 0x3b, 0x90, 0x98, 0x02, 0x00, 0x00}),
              "owner == console->who");
        check(bytes(x, 0x301acd, {0x0f, 0x85}) && bytes(x, 0x301ad3, {0x85, 0xc9, 0x0f, 0x85}), "local branch only without set points");
        check(bytes(x, 0x301adb, {0xa1, 0x8c, 0x61, 0xc0, 0x00}), "hook site");
        check(bytes(x, 0x301afd, {0xe8, 0x7e, 0x16, 0xf2, 0xff}), "skipped call to Build::clear_gather (0x623180)");
        check(bytes(x, 0x301b02, {0xa1, 0x00, 0xcd, 0xc8, 0x00}), "continuation reloads EAX for the feedback text");
        auto* copy = static_cast<byte*>(VirtualAlloc(nullptr, layout.size(), MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
        check(copy != nullptr, "copy image");
        std::memcpy(copy, x, layout.size());
        // Load away from the preferred base, as ASLR does in the game: the absolute operand changes.
        test_image::relocate(copy);
        check(!bytes(copy, 0x301adb, {0xa1, 0x8c, 0x61, 0xc0, 0x00}), "copy relocated away from 0x400000");
        rf::HookManager manager(copy, layout.size());
        const auto hooks = rf::multiplayer_city_gather::hooks_at(reinterpret_cast<std::uintptr_t>(copy));
        const auto original = hooks.at(0).expected;
        manager.install("city_gather", hooks);
        check(std::memcmp(copy + 0x301adb, original.data(), original.size()) != 0, "hook installed");
        manager.remove("city_gather");
        check(std::memcmp(copy + 0x301adb, original.data(), original.size()) == 0 && manager.count() == 0, "hook removed");
        VirtualFree(copy, 0, MEM_RELEASE);
        std::cout << "PASS original EXE: local feedback branch, skipped clear_gather, continuation, install and rollback\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
