// Tests for multiplayer_group_cache.
// Without arguments: a model of CommandPackage::add_group (EE 2024 EXE 0x54bb60) with the native order
// "update sender cache, then check space" runs through the wrapper, together with a receiver that
// keeps its own cache from the bytes actually sent. With the supported riseofnations.exe: checks the
// entry bytes, the cache writes before the space check, the cache reset in init_class, and installs
// and removes the hook on an unrelocated private copy. No game code is executed.
#include "fixes/multiplayer_group_cache/module.hpp"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#pragma comment(linker, "/EXPORT:RoNModBaseRequestSentGroupCacheV1=_FixtureSentGroupCache@4")
namespace {
std::uint32_t shared_status{};
unsigned shared_calls{};
RONModBaseHookConflictV1* observed_conflict{};
}
extern "C" std::uint32_t __stdcall FixtureSentGroupCache(RONModBaseHookConflictV1* conflict) {
    ++shared_calls;
    observed_conflict = conflict;
    if (conflict) {
        *conflict = {};
        if (shared_status == RONMODBASE_HOOK_GROUP_CONFLICT)
            std::memcpy(conflict->owner.owner, "fixture-group-owner", sizeof("fixture-group-owner"));
    }
    return shared_status;
}

namespace {
using byte = unsigned char;
void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }

std::uint32_t __stdcall shared_feature_enabled(void*, const char*) { return 0; }

void verify_shared_request() {
    namespace cache = rf::multiplayer_group_cache;
    RONModBaseHookConflictV1 conflict{};
    conflict.owner.owner[0] = '?';
    check(!cache::request_shared_from_host(nullptr, &conflict), "Missing host keeps the legacy path");
    const auto system = GetModuleHandleW(L"kernel32.dll");
    check(system && !cache::request_shared_from_host(system, &conflict),
          "An older provider without the additive export keeps the legacy path");
    check(!shared_calls && conflict.owner.owner[0] == '?', "Absent services do not alter conflict output");
    RoNFixesPluginHostV1 host{};
    check(!cache::request_shared(host, &conflict), "A missing host callback cannot select a shared provider");
    host.size = sizeof(host);
    host.feature_enabled = shared_feature_enabled;
    // Resolve the EXE hosting this callback, rather than a hard-coded DLL filename.
    for (const std::uint32_t status : {RONMODBASE_HOOK_GROUP_OK, RONMODBASE_HOOK_GROUP_REFUSED,
                              RONMODBASE_HOOK_GROUP_CONFLICT, RONMODBASE_HOOK_GROUP_UNAVAILABLE}) {
        shared_status = status;
        const auto calls = shared_calls;
        const auto result = cache::request_shared(host, &conflict);
        check(result.has_value() && *result == status && shared_calls == calls + 1 && observed_conflict == &conflict,
              "Every present-service status is retained, including OK zero, without authorizing legacy fallback");
        if (status == RONMODBASE_HOOK_GROUP_CONFLICT)
            check(std::string(conflict.owner.owner) == "fixture-group-owner", "Preserve the host's earlier owner");
    }
    shared_status = RONMODBASE_HOOK_GROUP_OK;
    check(cache::request_shared(host, nullptr) == static_cast<std::uint32_t>(RONMODBASE_HOOK_GROUP_OK) && observed_conflict == nullptr,
          "The shared request permits an omitted conflict result");
    std::cout << "PASS shared group cache: callback provider, missing host/export and all SDK results\n";
}

// Fake image holding the four cache globals at their RVAs.
byte* image;
std::uint8_t& num_sent() { return *reinterpret_cast<std::uint8_t*>(image + 0x8ae5fb); }
std::uint32_t& who_sent() { return *reinterpret_cast<std::uint32_t*>(image + 0x806354); }
std::int16_t* objects_sent() { return reinterpret_cast<std::int16_t*>(image + 0x8bfeb0); }

struct Group { std::uint32_t who; std::vector<std::int16_t> objects; };
struct Package { std::vector<byte> data; };      // capacity 0x200 as in the native package
Group* pending;

// Model of the native add_group order (0x54bc80-0x54bf2a): short form when equal to the cached group,
// otherwise write the cache first (0x54be33-0x54be63) and only then check the space (0x54bf25).
// __fastcall with one stack argument matches the native __thiscall(package, group).
int __fastcall model_add_group(void* package_ptr, void*, void*) {
    auto& package = *static_cast<Package*>(package_ptr);
    const auto& g = *pending;
    const auto n = static_cast<std::uint8_t>(g.objects.size());
    const bool same = who_sent() == g.who && num_sent() == n &&
        std::memcmp(objects_sent(), g.objects.data(), n * 2u) == 0;
    if (same) {
        if (package.data.size() + 3 > 0x200) return 0;
        package.data.insert(package.data.end(), {0, 0, static_cast<byte>(g.who)});
        return 1;
    }
    num_sent() = n;
    who_sent() = g.who;
    std::memcpy(objects_sent(), g.objects.data(), n * 2u);
    if (n == 0) return 0;
    if (package.data.size() + 3 + n * 2u > 0x200) return 0;
    package.data.insert(package.data.end(), {0, n, static_cast<byte>(g.who)});
    for (auto o : g.objects) { package.data.push_back(static_cast<byte>(o)); package.data.push_back(static_cast<byte>(o >> 8)); }
    return 1;
}

// Receiver: last group received per sender; a short form reuses it.
std::vector<std::int16_t> apply(const Package& p, std::vector<std::int16_t>& received) {
    std::vector<std::int16_t> last_target;
    for (std::size_t i = 0; i < p.data.size();) {
        const auto n = p.data[i + 1];
        if (n) { received.assign(n, 0); std::memcpy(received.data(), &p.data[i + 3], n * 2u); }
        last_target = received;
        i += 3 + n * 2u;
    }
    return last_target;
}

Group army(std::uint32_t who, std::int16_t first, int count) {
    Group g{who, {}};
    for (int i = 0; i < count; ++i) g.objects.push_back(static_cast<std::int16_t>(first + i));
    return g;
}

// Scenario from the audit: two large groups in one turn overflow the package; next turn orders B again.
unsigned scenario(bool fixed) {
    std::memset(image + 0x8ae5fb, 0, 1); who_sent() = 0xffffffff;   // init_class reset values
    std::memset(objects_sent(), 0, 0x100);
    const auto add = [&](Package& p, Group& g) {
        pending = &g;
        return fixed ? rf::multiplayer_group_cache::add_group(&p, nullptr, &g) : model_add_group(&p, nullptr, &g);
    };
    std::vector<std::int16_t> receiver;
    Group a = army(1, 100, 128), b = army(1, 300, 128);   // 259 bytes each, two exceed 512
    Package turn1;
    check(add(turn1, a) == 1, "group A fits");
    check(add(turn1, b) == 0, "group B overflows in the same turn");
    apply(turn1, receiver);
    Package turn2;
    check(add(turn2, b) == 1, "group B in the next turn");
    const auto target = apply(turn2, receiver);
    return target == b.objects ? 1u : 0u;
}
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

void run_binary(const std::filesystem::path& exe) {
    const auto identity = rf::inspect_binary(exe);
    check(rf::multiplayer_group_cache::check(identity).status == rf::Status::ok, "supported EXE");
    const auto layout = image_from_file(exe);
    const auto* x = layout.data();
    check(bytes(x, 0x54bb60, {0x55, 0x8b, 0xec, 0x6a, 0xff}), "add_group entry");
    check(bytes(x, 0x54be33, {0xa2, 0xfb, 0xe5, 0xca, 0x00}), "last_num_sent write");
    check(bytes(x, 0x54be38, {0x89, 0x0d, 0x54, 0x63, 0xc0, 0x00}), "last_who_sent write");
    check(bytes(x, 0x54be49, {0x68, 0xb0, 0xfe, 0xcb, 0x00}), "last_objects_sent copy");
    check(bytes(x, 0x54be5e, {0x68, 0xb0, 0xff, 0xcb, 0x00}), "last_uids_sent copy");
    check(bytes(x, 0x54bf25, {0x3d, 0x00, 0x02, 0x00, 0x00, 0x7f, 0xda}), "space check after the cache writes");
    check(bytes(x, 0x54bf06, {0x33, 0xc0}), "failure returns 0");
    check(bytes(x, 0x54c487, {0xc6, 0x05, 0xfb, 0xe5, 0xca, 0x00, 0x00}), "init_class resets last_num_sent");
    check(bytes(x, 0x54c499, {0xc7, 0x05, 0x54, 0x63, 0xc0, 0x00, 0xff, 0xff, 0xff, 0xff}), "init_class resets last_who_sent");
    auto* copy = static_cast<byte*>(VirtualAlloc(nullptr, layout.size(), MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    check(copy != nullptr, "copy image");
    std::memcpy(copy, x, layout.size());
    rf::HookManager manager(copy, layout.size());
    manager.install("group_cache", rf::multiplayer_group_cache::hooks_at(reinterpret_cast<std::uintptr_t>(copy)));
    check(!bytes(copy, 0x54bb60, {0x55, 0x8b, 0xec, 0x6a, 0xff}), "hook installed");
    manager.remove("group_cache");
    check(bytes(copy, 0x54bb60, {0x55, 0x8b, 0xec, 0x6a, 0xff}) && manager.count() == 0, "hook removed");
    VirtualFree(copy, 0, MEM_RELEASE);
    std::cout << "PASS original EXE: entry, cache writes before the space check, reset, install and rollback\n";
}

int main(int argc, char** argv) {
    try {
        verify_shared_request();
        image = static_cast<byte*>(VirtualAlloc(nullptr, 0x8c1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        check(image != nullptr, "fake image");
        rf::multiplayer_group_cache::hooks_at(reinterpret_cast<std::uintptr_t>(image));
        rf::multiplayer_group_cache::set_original_for_testing(reinterpret_cast<void*>(model_add_group));
        check(scenario(false) == 0, "vanilla model: order goes to the previous group");
        check(scenario(true) == 1, "fixed: order goes to the new group");
        // Zero valid units: vanilla clears the cache; the wrapper keeps it.
        Group a = army(2, 10, 5), empty{2, {}};
        Package p;
        who_sent() = 0xffffffff;
        pending = &a;
        check(rf::multiplayer_group_cache::add_group(&p, nullptr, &a) == 1, "send A");
        pending = &empty;
        check(rf::multiplayer_group_cache::add_group(&p, nullptr, &empty) == 0 && num_sent() == 5 && who_sent() == 2,
              "empty group keeps the cache");
        std::cout << "PASS group cache model: vanilla misdirects, fix sends the intended group, empty group\n";
        // The hook manager requires an empty trampoline receiver before it installs the real hook.
        rf::multiplayer_group_cache::set_original_for_testing(nullptr);
        if (argc == 2) run_binary(std::filesystem::canonical(argv[1]));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
