#include "module.hpp"
#include <algorithm>
#include <array>
#include <cstring>

// RecordGame::read_package reads the time of the next command package every frame and steps back 4 or 8 bytes when it is
// not due yet (EE 2024 EXE). The game's gzseek cannot step back in a compressed file: it unpacks the recording from the
// start again. The last 8 bytes are now kept, and a step back within them only moves a position. All other seeks,
// uncompressed files and damaged files stay native. The hooks sit in the gzip functions because RONModBase owns the calls
// inside read_package. The caller sees the same bytes, positions and end of file.
// Found and first fixed by Soul (soul-builds) in IRoN / RoN-Fix (MIT, replayread.c).
namespace rf::replay_fast_read {
namespace {
constexpr int kept_bytes = 8;
// zlib 1.1 gz_stream as 32-bit fields
constexpr int position = 5, error = 14, end_of_file = 15, uncompressed = 22, mode = 23;

struct Window {
    int* stream{};
    int end{};                        // real position of the stream
    int back{};                       // the caller stands this many bytes before it
    int known{};
    bool hidden_end{};                // end-of-file flag withheld while bytes are still to be delivered again
    std::array<unsigned char, kept_bytes> bytes{};
};
thread_local Window window;
thread_local bool native_call;        // the original gzseek calls gzread
void* original_read{};
void* original_seek{};

// The game's own functions: stream in ECX, second argument in EDX, third on the stack and removed by the caller.
__declspec(naked) int __cdecl call_original(void*, int*, std::uintptr_t, int) {
    __asm {
        mov ecx, dword ptr [esp + 8]
        mov edx, dword ptr [esp + 12]
        push dword ptr [esp + 16]
        call dword ptr [esp + 8]
        add esp, 4
        ret
    }
}

int native(void* function, int* stream, std::uintptr_t second, int third) {
    native_call = true;
    const int result = call_original(function, stream, second, third);
    native_call = false;
    return result;
}

bool usable(int* stream) {
    if (native_call || !stream || *reinterpret_cast<const char*>(stream + mode) != 'r' || stream[uncompressed] ||
        stream[error] == -1 || stream[error] == -3) return false;
    // Another stream, or this one was moved without the hooks.
    if (window.stream != stream || window.end != stream[position]) window = {stream, stream[position]};
    return true;
}

void restore_end(int* stream) {
    if (window.hidden_end) stream[end_of_file] = 1;
    window.hidden_end = false;
}

int __cdecl read(int* stream, unsigned char* output, int size) {
    if (!usable(stream) || size <= 0) return call_original(original_read, stream, reinterpret_cast<std::uintptr_t>(output), size);
    const int again = std::min(size, window.back);
    std::memcpy(output, window.bytes.data() + kept_bytes - window.back, static_cast<std::size_t>(again));
    window.back -= again;
    if (!window.back) restore_end(stream);
    if (again == size) return size;
    const int received = native(original_read, stream, reinterpret_cast<std::uintptr_t>(output + again), size - again);
    window.end = stream[position];
    if (received <= 0) return again ? again : received;
    const int fresh = std::min(received, kept_bytes);
    std::memmove(window.bytes.data(), window.bytes.data() + fresh, static_cast<std::size_t>(kept_bytes - fresh));
    std::memcpy(window.bytes.data() + kept_bytes - fresh, output + again + received - fresh, static_cast<std::size_t>(fresh));
    window.known = std::min(kept_bytes, window.known + received);
    return again + received;
}

int __cdecl seek(int* stream, int offset, int origin) {
    if (!usable(stream)) return call_original(original_seek, stream, static_cast<std::uintptr_t>(offset), origin);
    const int target = origin == 1 ? stream[position] - window.back + offset : offset;
    const int back = stream[position] - target;
    if (target >= 0 && back >= 0 && back <= window.known) {
        window.back = back;
        if (!back) restore_end(stream);
        else if (stream[end_of_file]) {
            stream[end_of_file] = 0;
            window.hidden_end = true;
        }
        return target;
    }
    restore_end(stream);
    const int result = native(original_seek, stream, static_cast<std::uintptr_t>(target), 0);
    window = {stream, stream[position]};
    return result;
}

__declspec(naked) void read_entry() {
    __asm {
        push dword ptr [esp + 4]
        push edx
        push ecx
        call read
        add esp, 12
        ret
    }
}

__declspec(naked) void seek_entry() {
    __asm {
        push dword ptr [esp + 4]
        push edx
        push ecx
        call seek
        add esp, 12
        ret
    }
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Unpack a recording only once during playback"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t) {
    window = {};
    native_call = false;
    return {
        {"replay_gzip_read", 0x109140, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08}, HookKind::inline_hook,
         reinterpret_cast<void*>(read_entry), &original_read},
        {"replay_gzip_seek", 0x1094b0, {0x55, 0x8b, 0xec, 0x51, 0x56, 0x57}, HookKind::inline_hook,
         reinterpret_cast<void*>(seek_entry), &original_seek},
    };
}
}
