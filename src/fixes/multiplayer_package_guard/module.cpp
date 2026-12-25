#include "module.hpp"
#include "../multiplayer_event_log.hpp"

// Two network messages are used without validating their fields (EE 2024 EXE).
// CommandManager::process_command_package_data copies a signed 16-bit length: a negative value becomes a
// copy of almost 4 GB. Its signed player slot selects one of eight queues unchecked. DropControl::process_drop_vote uses a byte as index into
// eight votes: slot 8 is the vote's start time, and later slots reach the module's array headers.
// Soul (soul-builds) pointed out both in IRoN / RoN-Fix, commit b12f111 (MIT), which logs them.
namespace rf::multiplayer_package_guard {
namespace {
constexpr int player_slots = 8;   // package queues and votes
using Package = int (__stdcall*)(const unsigned char*, int);
using Vote = int (__stdcall*)(const unsigned char*);
Package original_package{};
Vote original_vote{};
multiplayer_event_log::Budget package_log{8}, vote_log{8};

int __stdcall process_package(const unsigned char* message, int sender) {
    if (message) {
        const int length = *reinterpret_cast<const short*>(message + 6);
        const int slot = static_cast<signed char>(message[5]);
        if (length < 0 || slot < 0 || slot >= player_slots) {
            multiplayer_event_log::write(package_log, "multiplayer_package_guard", "dropped a command package with slot %d and length %d", slot, length);
            return 0;
        }
    }
    return original_package(message, sender);
}

int __stdcall process_vote(const unsigned char* message) {
    if (message && message[1] >= player_slots) {
        multiplayer_event_log::write(vote_log, "multiplayer_package_guard", "dropped a vote from slot %u", message[1]);
        return 0;
    }
    return original_vote(message);
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Reject malformed command packages and drop votes"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t) {
    package_log.reset();
    vote_log.reset();
    const std::vector<std::uint8_t> entry{0x53, 0x8b, 0xdc, 0x83, 0xec, 0x08};
    return {
        {"command_package_length", 0x53fcd0, entry, HookKind::inline_hook, reinterpret_cast<void*>(process_package),
         reinterpret_cast<void**>(&original_package)},
        {"drop_vote_slot", 0x558c20, entry, HookKind::inline_hook, reinterpret_cast<void*>(process_vote),
         reinterpret_cast<void**>(&original_vote)},
    };
}
}
