#include "artifact.hpp"

#include "mods/runtime_observation.hpp"
#include <RoNFixes/mod_events.h>
#include <windows.h>
#include <intrin.h>
#include <cerrno>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>

namespace rf::mod_observation {
namespace {

// EE 14787288 String::str reads a const buffer from the first word or the
// first pointer in the StringGuts object. The offset is measured in UTF-16
// code units. File::open stores the content-resolved String at File + 8.
struct NativeString {
    std::uintptr_t data;
    std::uint16_t constant_length;
    std::uint16_t offset;
    std::uint16_t length;
    std::uint8_t flags;
    std::uint8_t module;
};
static_assert(sizeof(NativeString) == 12 && offsetof(NativeString, length) == 8);

bool copy_native(std::uintptr_t source, void* destination, std::size_t count) noexcept {
    SIZE_T copied{};
    return source && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(source),
                                       destination, count, &copied) != FALSE && copied == count;
}

struct PreserveThreadState {
    alignas(16) unsigned char floating[512];
    DWORD last_error{};
    int crt_error{};

    PreserveThreadState() noexcept {
        _fxsave(floating);
        last_error = GetLastError();
        crt_error = errno;
    }
    ~PreserveThreadState() {
        errno = crt_error;
        SetLastError(last_error);
        _fxrstor(floating);
    }
};

void observe(RoNFixesModEventKind kind, std::uintptr_t native_string, std::uintptr_t native_argument_address = 0) noexcept {
    PreserveThreadState preserve;
    try {
        NativeString string{};
        if (!copy_native(native_string, &string, sizeof(string)) || !string.data ||
            !string.length || string.length > 32767) return;
        auto text = string.data;
        if (!(string.flags & 1) && !copy_native(string.data, &text, sizeof(text))) return;
        const auto displacement = static_cast<std::uintptr_t>(string.offset) * sizeof(wchar_t);
        if (!text || text > (std::numeric_limits<std::uintptr_t>::max)() - displacement) return;
        text += displacement;
        if (native_argument_address) {
            std::uintptr_t argument{};
            if (!copy_native(native_argument_address, &argument, sizeof(argument)) || argument != text) return;
        }

        std::wstring path(static_cast<std::size_t>(string.length) + 1, L'\0');
        if (!copy_native(text, path.data(), path.size() * sizeof(wchar_t)) || path.back() != L'\0') return;
        const std::wstring_view name(path.data(), string.length);
        if (name.find(L'\0') == name.npos) mods::observe_artifact(kind, name);
    } catch (...) {
        // Observation cannot change a native save, load or replay operation.
    }
}

template<RoNFixesModEventKind Kind, std::uint32_t NameOffset>
void observe_closed_save(safetyhook::Context& context) noexcept {
    // At all four sites ESI is the eventual native result. On the deferred
    // multiplayer overwrite branch the File name stays empty, so no event
    // is published until the later save invocation actually opens a file.
    if (!context.esi) observe(Kind, context.ebp - NameOffset);
}

void observe_replay_rename(safetyhook::Context& context) noexcept {
    // _wrename is cdecl, so its successful return is in EAX and its
    // destination argument is still at ESP+4 before caller cleanup.
    if (context.eax) return;
    observe(RF_MOD_REPLAY_PROMOTED, context.ebx, context.esp + sizeof(std::uintptr_t));
}

void observe_replay_header(safetyhook::Context& context) noexcept {
    // EDI still points to this RecordGame; its File begins at +0x40.
    observe(RF_MOD_REPLAY_HEADER_ACCEPTED, context.edi + 0x48);
}

}

std::vector<HookRequest> artifact_hooks(const BuildIdentity& identity) {
    if (!is_ee2024(identity)) throw std::runtime_error("Unsupported save and replay observation build");
    // All six spans contain only complete instructions and no image-base
    // relocations. HookManager validates the guarded bytes before activation.
    return {
        {"save_writer_finished", 0x1a8627, {0xc6,0x45,0xfc,0x00,0x8d,0x4d,0x9c}, HookKind::mid_hook,
            reinterpret_cast<void*>(observe_closed_save<RF_MOD_SAVE_WRITER_FINISHED, 0x64>)},
        {"ctw_save_writer_finished", 0x3a79b9, {0xc6,0x45,0xfc,0x01,0x8d,0x4d,0x98}, HookKind::mid_hook,
            reinterpret_cast<void*>(observe_closed_save<RF_MOD_SAVE_WRITER_FINISHED, 0x68>)},
        {"save_reader_finished", 0x1a767f, {0xc7,0x45,0xfc,0xff,0xff,0xff,0xff}, HookKind::mid_hook,
            reinterpret_cast<void*>(observe_closed_save<RF_MOD_SAVE_READER_FINISHED, 0x60>)},
        {"ctw_save_reader_finished", 0x3a7cba, {0xc7,0x45,0xfc,0xff,0xff,0xff,0xff}, HookKind::mid_hook,
            reinterpret_cast<void*>(observe_closed_save<RF_MOD_SAVE_READER_FINISHED, 0x54>)},
        {"replay_promoted", 0x552d2a, {0x83,0xc4,0x08,0x8b,0xcb}, HookKind::mid_hook,
            reinterpret_cast<void*>(observe_replay_rename)},
        {"replay_header_accepted", 0x55378a, {0x5f,0x5e,0xb8,0x01,0x00,0x00,0x00}, HookKind::mid_hook,
            reinterpret_cast<void*>(observe_replay_header)},
    };
}

}
