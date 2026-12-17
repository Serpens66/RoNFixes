// Tests for multiplayer_drop_resend.
// Without arguments: models the native wire path (CommandPackage::send encodes, the FIFO keeps encoded
// bytes, process_all decodes in place and counts size to 0) and checks that vanilla resends wrong bytes
// while the fix resends the original wire bytes for unprocessed and processed entries.
// With the supported riseofnations.exe: checks the FIFO store, the decode/consume in process_all, the
// encode in send, the resend call site and the hook bytes in the unrelocated image, plus install and
// rollback on a private copy. No game code is executed.
#include "fixes/multiplayer_drop_resend/module.hpp"
#include <windows.h>
#include <RoNFixes/command_packages.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#pragma comment(linker, "/EXPORT:RoNModBaseSubscribeCommandPackagesV1=_FixtureSubscribe@8")
namespace {
unsigned calls{};
std::uint32_t status{};
std::uint32_t __stdcall feature_enabled(void*, const char*) { return 1; }
}
extern "C" std::uint32_t __stdcall FixtureSubscribe(
    const RONModBaseCommandPackageSubscriberV1* observer, RONModBaseHookConflictV1* conflict) {
    ++calls;
    if (!observer || observer->size != sizeof(*observer) || !observer->before || observer->after ||
        observer->companion_count != 1 || !observer->companion_hooks || !conflict) return 999;
    const auto& hook = observer->companion_hooks[0];
    if (hook.image != GetModuleHandleW(nullptr) || hook.rva != 0x552445 || !hook.destination ||
        hook.kind != RF_HOOK_MID || std::strcmp(hook.feature_id, "multiplayer_drop_resend")) return 999;
    if (status == RONMODBASE_HOOK_GROUP_CONFLICT)
        std::memcpy(conflict->owner.owner, "prior", sizeof("prior"));
    return status;
}

namespace {
using byte = unsigned char;
namespace dr = rf::multiplayer_drop_resend;
void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }
constexpr std::uint16_t key = 0x5a3c;

struct Package { std::array<byte, dr::package_bytes> raw{}; };
void set_header(Package& p, std::uint32_t stamp, std::uint32_t play, std::uint32_t valid, std::uint16_t size) {
    std::memcpy(p.raw.data(), &stamp, 4); std::memcpy(p.raw.data() + 4, &play, 4);
    std::memcpy(p.raw.data() + 8, &valid, 4); std::memcpy(p.raw.data() + 0x10, &size, 2);
}
std::uint16_t size_of(const byte* p) { std::uint16_t s; std::memcpy(&s, p + 0x10, 2); return s; }

// Model of CommandPackage::send: wire payload = encode(this->data[0..size)).
std::vector<byte> send_wire(const byte* package) {
    std::vector<byte> wire(package + 0x12, package + 0x12 + size_of(package));
    dr::apply_wire_key(wire, key);
    return wire;
}

void shared_provider() {
    RoNFixesPluginHostV1 host{};
    host.size = sizeof(host);
    const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    RONModBaseHookConflictV1 conflict{};
    check(!dr::subscribe_shared(host, base, &conflict), "missing callback");
    // Resolver only inspects the address. This provider lacks the additive export.
    host.feature_enabled = std::bit_cast<decltype(host.feature_enabled)>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetCurrentProcessId"));
    check(host.feature_enabled != nullptr, "legacy provider fixture");
    check(!dr::subscribe_shared(host, base, &conflict) && !calls, "legacy provider without export");
    host.feature_enabled = feature_enabled;
    for (auto result : {RONMODBASE_HOOK_GROUP_OK, RONMODBASE_HOOK_GROUP_REFUSED,
                        RONMODBASE_HOOK_GROUP_CONFLICT, RONMODBASE_HOOK_GROUP_UNAVAILABLE}) {
        status = result;
        const auto before = calls;
        check(dr::subscribe_shared(host, base, &conflict) == status && calls == before + 1,
              "callback host must register the companion once and preserve every service result");
        if (result == RONMODBASE_HOOK_GROUP_CONFLICT)
            check(!std::strcmp(conflict.owner.owner, "prior"), "prior hook owner");
    }
}

void model() {
    std::vector<byte> plain(77);   // odd length: last byte stays unencoded on the wire
    for (std::size_t i = 0; i < plain.size(); ++i) plain[i] = static_cast<byte>(i * 37 + 11);
    Package original; set_header(original, 41, 3, 1, 77);
    std::copy(plain.begin(), plain.end(), original.raw.begin() + 0x12);
    const auto wire = send_wire(original.raw.data());
    check(wire != plain && wire.back() == plain.back(), "send encodes words, keeps the odd byte");

    // Receiver FIFO entry: encoded payload as received (process_command_package_data memcpy).
    Package fifo; set_header(fifo, 41, 3, 1, 77);
    std::copy(wire.begin(), wire.end(), fifo.raw.begin() + 0x12);
    dr::forget_all_for_testing();
    check(send_wire(fifo.raw.data()) != wire, "vanilla: unprocessed entry goes out double-encoded");
    check(send_wire(dr::prepare_for_testing(fifo.raw.data(), key)) == wire, "fixed: unprocessed entry resends the original bytes");

    // process_all: remember (fix) at entry, then decode in place, size to 0, valid to 0.
    dr::remember_for_testing(fifo.raw.data());
    std::vector<byte> decoded(fifo.raw.begin() + 0x12, fifo.raw.begin() + 0x12 + 77);
    dr::apply_wire_key(decoded, key);
    std::copy(decoded.begin(), decoded.end(), fifo.raw.begin() + 0x12);
    set_header(fifo, 41, 3, 0, 0);
    check(send_wire(fifo.raw.data()).empty(), "vanilla: processed entry goes out empty");
    check(send_wire(dr::prepare_for_testing(fifo.raw.data(), key)) == wire, "fixed: processed entry resends the original bytes");
    // Even if processing had changed the payload bytes, the remembered encoded copy is used.
    std::fill(fifo.raw.begin() + 0x12, fifo.raw.begin() + 0x12 + 77, byte{0xee});
    check(send_wire(dr::prepare_for_testing(fifo.raw.data(), key)) == wire, "fixed: independent of payload changes after decoding");

    // A reused FIFO slot with another stamp and no new copy falls back to the native behaviour.
    set_header(fifo, 42, 3, 0, 0);
    check(dr::prepare_for_testing(fifo.raw.data(), key) == fifo.raw.data(), "stale copy is not used");
    // Empty package.
    Package empty; set_header(empty, 7, 1, 1, 0);
    check(send_wire(dr::prepare_for_testing(empty.raw.data(), key)).empty(), "empty package stays empty");
    std::cout << "PASS resend model: vanilla double-encodes or empties, fix resends the original wire bytes\n";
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
    check(dr::check(rf::inspect_binary(exe)).status == rf::Status::ok, "supported EXE");
    const auto layout = image_from_file(exe);
    const auto* x = layout.data();
    check(bytes(x, 0x54c500, {0x53, 0x8b, 0xdc, 0x83, 0xec, 0x08}), "process_all entry");
    check(bytes(x, 0x54c651, {0x0f, 0x10, 0x04, 0x4e}) && bytes(x, 0x54c65b, {0x66, 0x0f, 0xef, 0xc1}) && bytes(x, 0x54c65f, {0x0f, 0x11, 0x40, 0xd0}),
          "process_all decodes in place");
    check(bytes(x, 0x54c717, {0x66, 0x29, 0x07}) && bytes(x, 0x54c7c9, {0xc7, 0x40, 0x08, 0x00, 0x00, 0x00, 0x00}), "process_all consumes size, clears valid");
    check(bytes(x, 0x54c31d, {0x8b, 0x40, 0x10, 0xc1, 0xe8, 0x08}), "send key = info.seed >> 8");
    check(bytes(x, 0x54c3d8, {0x66, 0x33, 0xd3}) && bytes(x, 0x54c3f1, {0x8a, 0x04, 0x0a, 0x88, 0x82}), "send XORs words, copies the odd byte");
    check(bytes(x, 0x55243d, {0x8b, 0x4d, 0xfc, 0x6a, 0x00, 0x8d, 0x49, 0x10, 0xe8, 0x96, 0x9d, 0xff, 0xff}), "resend passes the FIFO entry to send");
    check(bytes(x, 0x5523b4, {0x69, 0xc6, 0x18, 0x02, 0x00, 0x00}), "FIFO entry size 0x218");
    auto* copy = static_cast<byte*>(VirtualAlloc(nullptr, layout.size(), MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    check(copy != nullptr, "copy image");
    std::memcpy(copy, x, layout.size());
    rf::HookManager manager(copy, layout.size());
    const auto hooks = dr::hooks_at(reinterpret_cast<std::uintptr_t>(copy));
    manager.install("drop_resend", hooks);
    manager.remove("drop_resend");
    for (const auto& hook : hooks)
        check(std::memcmp(copy + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "restored " + hook.name);
    check(manager.count() == 0, "all hooks removed");
    VirtualFree(copy, 0, MEM_RELEASE);
    std::cout << "PASS original EXE: FIFO store/decode/consume, send encoding, resend call site, install and rollback\n";
}
}

int main(int argc, char** argv) {
    try {
        shared_provider();
        model();
        if (argc == 2) binary(std::filesystem::canonical(argv[1]));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
