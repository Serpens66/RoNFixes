#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#if __has_include(<RoNFixes/command_packages.h>)
#include <RoNFixes/command_packages.h>
#endif
#ifndef RONMODBASE_REQUEST_SENT_GROUP_CACHE_V1_EXPORT
// Older pinned SDKs do not declare this additive service. Resolve its unchanged
// V1 signature at runtime while retaining their standalone legacy build.
#define RONMODBASE_REQUEST_SENT_GROUP_CACHE_V1_EXPORT "RoNModBaseRequestSentGroupCacheV1"
using RONModBaseRequestSentGroupCacheV1Fn = std::uint32_t (__stdcall *)(RONModBaseHookConflictV1*);
#endif
#include <bit>
#include <cstring>

// CommandPackage::add_group (EE 2024 EXE, RVA 0x54bb60) sends a group as "0,0,who" when it equals the
// last sent group, otherwise in full. Before the full form it updates the sender cache
// (0x54be33-0x54be63) and only then checks whether the group still fits into the 512-byte package
// (0x54bf25). When it does not fit, or when the group has no valid units, it returns 0 with the cache
// already changed. Receivers never saw that group, so the next order to it goes out in short form and
// every peer, including the sender by loopback, applies it to the group sent before. This wrapper
// restores the cache when the native call adds nothing. Only the sender changes; peers are unaffected.
namespace rf::multiplayer_group_cache {
namespace {
constexpr std::uint32_t add_group_rva = 0x54bb60;
constexpr std::uint32_t last_num_sent_rva = 0x8ae5fb;     // uchar
constexpr std::uint32_t last_who_sent_rva = 0x806354;     // int
constexpr std::uint32_t last_objects_sent_rva = 0x8bfeb0; // short[128]
constexpr std::uint32_t last_uids_sent_rva = 0x8bffb0;    // short[128]
constexpr std::size_t group_bytes = 0x100;
std::uintptr_t image_base;
void* original_add_group;
multiplayer_event_log::Budget cache_log{32};

struct Snapshot {
    std::uint8_t num;
    std::uint32_t who;
    std::uint8_t objects[group_bytes];
    std::uint8_t uids[group_bytes];
};

void copy_out(Snapshot& s) {
    std::memcpy(&s.num, reinterpret_cast<const void*>(image_base + last_num_sent_rva), sizeof s.num);
    std::memcpy(&s.who, reinterpret_cast<const void*>(image_base + last_who_sent_rva), sizeof s.who);
    std::memcpy(s.objects, reinterpret_cast<const void*>(image_base + last_objects_sent_rva), group_bytes);
    std::memcpy(s.uids, reinterpret_cast<const void*>(image_base + last_uids_sent_rva), group_bytes);
}

void copy_in(const Snapshot& s) {
    std::memcpy(reinterpret_cast<void*>(image_base + last_num_sent_rva), &s.num, sizeof s.num);
    std::memcpy(reinterpret_cast<void*>(image_base + last_who_sent_rva), &s.who, sizeof s.who);
    std::memcpy(reinterpret_cast<void*>(image_base + last_objects_sent_rva), s.objects, group_bytes);
    std::memcpy(reinterpret_cast<void*>(image_base + last_uids_sent_rva), s.uids, group_bytes);
}
}

int __fastcall add_group(void* package, void*, void* group) {
    Snapshot before;
    copy_out(before);
    using AddGroup = int(__thiscall*)(void*, void*);
    const int added = reinterpret_cast<AddGroup>(original_add_group)(package, group);
    // Nothing was written to the package: the receivers' caches are unchanged, so keep ours equal.
    if (added == 0) {
        Snapshot after;
        copy_out(after);
        if (std::memcmp(&after.num, &before.num, 1) || after.who != before.who ||
            std::memcmp(after.objects, before.objects, group_bytes) || std::memcmp(after.uids, before.uids, group_bytes)) {
            copy_in(before);
            multiplayer_event_log::write(cache_log, "multiplayer_group_cache",
                                         "add_group added nothing; restored the sent group cache (%u units) instead of the unsent group (%u units)",
                                         before.num, after.num);
        }
    }
    return added;
}

void set_original_for_testing(void* original) { original_add_group = original; }

std::optional<std::uint32_t> request_shared_from_host(void* host, RONModBaseHookConflictV1* conflict) {
    if (!host) return std::nullopt;
    const auto request = reinterpret_cast<RONModBaseRequestSentGroupCacheV1Fn>(
        GetProcAddress(static_cast<HMODULE>(host), RONMODBASE_REQUEST_SENT_GROUP_CACHE_V1_EXPORT));
    if (!request) return std::nullopt;
    // A present service is authoritative; refusal must not trigger a private hook.
    return request(conflict);
}

std::optional<std::uint32_t> request_shared(const RoNFixesPluginHostV1& host, RONModBaseHookConflictV1* conflict) {
    HMODULE provider{};
    if (!host.feature_enabled || !GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            std::bit_cast<LPCWSTR>(host.feature_enabled), &provider)) return std::nullopt;
    return request_shared_from_host(provider, conflict);
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Keep the sent group cache when add_group adds nothing"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported command package build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    cache_log.reset();
    return {{"group_cache_add_group", add_group_rva, {0x55, 0x8b, 0xec, 0x6a, 0xff}, HookKind::inline_hook,
             reinterpret_cast<void*>(add_group), &original_add_group}};
}
}
