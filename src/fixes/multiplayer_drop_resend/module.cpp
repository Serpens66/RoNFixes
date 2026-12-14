#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#if __has_include(<RoNFixes/command_packages.h>)
#include <RoNFixes/command_packages.h>
#else
// The pinned baseline SDK predates this additive export. Keep the V1 layout
// here until that dependency is updated, and resolve the service at runtime.
#define RONMODBASE_SUBSCRIBE_COMMAND_PACKAGES_V1_EXPORT "RoNModBaseSubscribeCommandPackagesV1"
struct RONModBaseCommandPackageV1 {
    std::uint32_t size;
    std::int32_t frame;
    std::uint32_t stamp;
    std::int32_t player;
    const void* native_package;
    const std::uint8_t* payload;
    std::uint32_t payload_size;
};
using RONModBaseOnCommandPackageV1Fn = void (__stdcall *)(const RONModBaseCommandPackageV1*);
struct RONModBaseCommandPackageSubscriberV1 {
    std::uint32_t size;
    RONModBaseOnCommandPackageV1Fn before;
    RONModBaseOnCommandPackageV1Fn after;
    const RoNFixesHookV1* companion_hooks;
    std::uint32_t companion_count;
};
using RONModBaseSubscribeCommandPackagesV1Fn = std::uint32_t (__stdcall *)(
    const RONModBaseCommandPackageSubscriberV1*, RONModBaseHookConflictV1*);
#endif
#include <cstring>
#include <unordered_map>
#include <vector>

// When a player is dropped, DropControl::process_need_syncs calls PackageFifo::resend (EE 2024 EXE,
// 0x552380) for the dropped player's FIFO so that peers missing some of its last packages get them.
// resend passes each FIFO entry to CommandPackage::send (0x54c1e0), which XOR-encodes the payload with
// (seed >> 8). The FIFO, however, holds the payload as received (already encoded; memcpy in
// process_command_package_data), and CommandPackage::process_all (0x54c500) decodes it in place and
// counts size down to 0. So vanilla resends unprocessed entries double-encoded (the receiver decodes
// garbage) and processed entries as empty packages with a valid stamp: a peer that lacked the package
// applies wrong or no commands. This module keeps an encoded copy of every FIFO entry when processing
// starts and, right before the send in resend, passes a decoded working copy instead, so the wire
// bytes equal the original transmission. Without a matching copy the native behaviour stays.
namespace rf::multiplayer_drop_resend {
namespace {
constexpr std::uint32_t process_all_rva = 0x54c500;     // CommandPackage::process_all entry
constexpr std::uint32_t resend_send_call_rva = 0x552445; // call CommandPackage::send in resend
constexpr std::uint32_t fifos_rva = 0xa901a0;           // command_manager.package_fifos (VA 0xe901a0)
constexpr std::uint32_t fifo_stride = 0x29f0;
constexpr std::uint32_t game_pointer_rva = 0x8061ec;     // GameAccess::game, info.seed at +0x10
std::uintptr_t image_base;

struct Copy { std::uint32_t stamp; std::uint16_t size; std::vector<std::uint8_t> payload; };
std::unordered_map<std::uintptr_t, Copy> copies;
alignas(16) std::uint8_t working[package_bytes];
multiplayer_event_log::Budget resend_log{16};
// One line per resend burst (one dropped player's FIFO): every line is flushed to disk on the game thread
// while the other peers wait at the SyncPoint, so a line per package would add avoidable latency.
std::uint32_t burst_slot = 0xffffffffu;
std::uint64_t burst_tick;

std::uint32_t u32(const std::uint8_t* p, std::size_t o) { std::uint32_t v; std::memcpy(&v, p + o, 4); return v; }
std::uint16_t size_of(const std::uint8_t* p) {
    std::int16_t v; std::memcpy(&v, p + 0x10, 2);
    return static_cast<std::uint16_t>(v < 0 ? 0 : (v > static_cast<std::int16_t>(payload_bytes) ? payload_bytes : v));
}

void remember(const std::uint8_t* package) {
    const auto size = size_of(package);
    copies[reinterpret_cast<std::uintptr_t>(package)] =
        {u32(package, 0), size, std::vector<std::uint8_t>(package + 0x12, package + 0x12 + size)};
}

const std::uint8_t* prepare(const std::uint8_t* package, std::uint16_t key, const char** source = nullptr) {
    const char* unused;
    if (!source) source = &unused;
    std::memcpy(working, package, package_bytes);
    if (u32(package, 8) != 0) {
        // Not processed yet: payload still encoded in the FIFO entry.
        apply_wire_key({working + 0x12, size_of(package)}, key);
        *source = "unprocessed entry";
        return working;
    }
    const auto found = copies.find(reinterpret_cast<std::uintptr_t>(package));
    if (found == copies.end() || found->second.stamp != u32(package, 0)) {   // native
        *source = "no kept copy, native";
        return package;
    }
    *source = "kept copy";
    const auto size = found->second.size;
    std::memcpy(working + 0x10, &size, 2);
    std::memcpy(working + 0x12, found->second.payload.data(), size);
    apply_wire_key({working + 0x12, size}, key);
    return working;
}

void remember_received(const void* package) {
    const auto address = reinterpret_cast<std::uintptr_t>(package);
    const auto first = image_base + fifos_rva;
    if (address >= first && address < first + 8 * fifo_stride)
        remember(static_cast<const std::uint8_t*>(package));
}

void on_process_all(safetyhook::Context& context) {
    remember_received(reinterpret_cast<const void*>(context.ecx));
}

void __stdcall before_package(const RONModBaseCommandPackageV1* event) {
    remember_received(event->native_package);
}

void on_resend_send(safetyhook::Context& context) {
    const auto game = u32(reinterpret_cast<const std::uint8_t*>(image_base + game_pointer_rva), 0);
    if (!game) return;
    const auto key = static_cast<std::uint16_t>(u32(reinterpret_cast<const std::uint8_t*>(game), 0x10) >> 8);
    const auto package = reinterpret_cast<const std::uint8_t*>(context.ecx);
    const char* source = "";
    const auto sent = prepare(package, key, &source);
    context.ecx = reinterpret_cast<std::uintptr_t>(sent);
    if (sent == package) return;   // native bytes: nothing changed, nothing to report
    const auto slot = u32(package, 4);
    const auto now = GetTickCount64();
    const bool new_burst = slot != burst_slot || now - burst_tick > 2000;
    burst_slot = slot;
    burst_tick = now;
    if (!new_burst) return;
    std::uint16_t size;
    std::memcpy(&size, sent + 0x10, 2);
    multiplayer_event_log::write(resend_log, "multiplayer_drop_resend",
                                 "resending slot %u with original payloads; first stamp=%u size=%u from %s",
                                 slot, u32(package, 0), size, source);
}

void reset(std::uintptr_t base) {
    image_base = base;
    copies.clear();
    resend_log.reset();
    burst_slot = 0xffffffffu;
}

HookRequest resend_plan() {
    return {"drop_resend_prepare", resend_send_call_rva, {0xe8, 0x96, 0x9d, 0xff, 0xff},
            HookKind::mid_hook, reinterpret_cast<void*>(on_resend_send)};
}
}

void apply_wire_key(std::span<std::uint8_t> payload, std::uint16_t key) {
    for (std::size_t i = 0; i + 1 < payload.size(); i += 2) {
        std::uint16_t word;
        std::memcpy(&word, payload.data() + i, 2);
        word ^= key;
        std::memcpy(payload.data() + i, &word, 2);
    }
}

void remember_for_testing(const std::uint8_t* package) { remember(package); }
const std::uint8_t* prepare_for_testing(const std::uint8_t* package, std::uint16_t key) { return prepare(package, key); }
void forget_all_for_testing() { copies.clear(); }

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Resend dropped players' packages with their original payload"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported package FIFO build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    reset(base);
    return {
        {"drop_resend_remember", process_all_rva, {0x53, 0x8b, 0xdc, 0x83, 0xec, 0x08}, HookKind::mid_hook,
         reinterpret_cast<void*>(on_process_all)},
        resend_plan(),
    };
}

std::optional<std::uint32_t> subscribe_shared(std::uintptr_t base, RONModBaseHookConflictV1* conflict) {
    const auto host = GetModuleHandleW(L"RONModBase.dll");
    if (!host) return std::nullopt;
    const auto subscribe = reinterpret_cast<RONModBaseSubscribeCommandPackagesV1Fn>(
        GetProcAddress(host, RONMODBASE_SUBSCRIBE_COMMAND_PACKAGES_V1_EXPORT));
    if (!subscribe) return std::nullopt;
    reset(base);
    const auto plan = resend_plan();
    const RoNFixesHookV1 companion{sizeof(companion), reinterpret_cast<void*>(base), plan.rva, plan.name.c_str(),
        "multiplayer_drop_resend", plan.expected.data(), static_cast<std::uint32_t>(plan.expected.size()),
        RF_HOOK_MID, plan.destination, nullptr};
    const RONModBaseCommandPackageSubscriberV1 observer{sizeof(observer), before_package, nullptr, &companion, 1};
    return subscribe(&observer, conflict);
}
}
