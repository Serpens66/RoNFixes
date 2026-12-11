#include "module.hpp"
#include "core/platform.hpp"
#include <windows.h>
#include <d3d11.h>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <stdexcept>

namespace rf::terrain_vertex_growth {
namespace {
static_assert(sizeof(Stream) == 0x5c);
static_assert(offsetof(Stream, gpu) == 0x14 && offsetof(Stream, cpu) == 0x1c);
static_assert(offsetof(Stream, descriptor) == 0x40);
static_assert(sizeof(BufferDesc) == sizeof(D3D11_BUFFER_DESC));
std::uintptr_t executable_base;
std::mutex retry_mutex;
Retry retry;
thread_local bool pass_failed;
#ifdef RONFIXES_TESTING
Device* simulated_device;
std::uint64_t (*simulated_clock)() noexcept;
#endif

template<class T> T& field(std::uintptr_t object, std::ptrdiff_t offset) noexcept {
    return *reinterpret_cast<T*>(object + offset);
}

std::uint64_t now() noexcept {
#ifdef RONFIXES_TESTING
    if (simulated_clock) return simulated_clock();
#endif
    return GetTickCount64();
}

class GraphicsDevice final : public Device {
    std::uintptr_t base_;
public:
    explicit GraphicsDevice(std::uintptr_t base) : base_(base) {}
    std::byte* allocate(std::size_t size) noexcept override {
        return static_cast<std::byte*>(field<void* (__cdecl*)(std::size_t)>(base_, 0xc42ac)(size));
    }
    void free(std::byte* pointer) noexcept override {
        field<void (__cdecl*)(void*)>(base_, 0xc42a8)(pointer);
    }
    bool create(const BufferDesc& descriptor, void*& output) noexcept override {
        const auto system = field<std::uintptr_t>(base_, 0xfb3a0);
        if (!system) return false;
        auto* device = field<ID3D11Device*>(system, 0x478);
        if (!device) return false;
        D3D11_BUFFER_DESC native{};
        std::memcpy(&native, &descriptor, sizeof(native));
        ID3D11Buffer* buffer{};
        const auto status = device->CreateBuffer(&native, nullptr, &buffer);
        output = buffer;
        return SUCCEEDED(status) && buffer;
    }
    void release(void* pointer) noexcept override {
        static_cast<ID3D11Buffer*>(pointer)->Release();
    }
    void account(std::uint32_t old_bytes, std::uint32_t new_bytes) noexcept override {
        field<std::uint32_t>(base_, 0xfbbfc) += new_bytes - old_bytes;
        const auto profile = field<std::uintptr_t>(base_, 0xfdc9c);
        if (profile) {
            const auto vtable = field<std::uintptr_t>(profile, 0);
            using Notify = void (__thiscall*)(void*, std::uint32_t);
            field<Notify>(vtable, 0x78)(reinterpret_cast<void*>(profile), old_bytes);
            field<Notify>(vtable, 0x74)(reinterpret_cast<void*>(profile), new_bytes);
        }
    }
};

bool grow_terrain(Stream& stream, std::uint32_t requested) noexcept {
    if (requested / 25 >= 0xffff) return false;
#ifdef RONFIXES_TESTING
    if (simulated_device) return grow(stream, requested, *simulated_device);
#endif
    // d3dgl is loaded by the game after bootstrap. Check its loaded identity
    // before using the audited object layout or the DLL's own allocator.
    const auto graphics = GetModuleHandleW(L"d3dgl.dll");
    if (!graphics) return false;
    const auto base = reinterpret_cast<std::uintptr_t>(graphics);
    if (stream.base_fields[0] != base + 0xe784c) return false;
    static std::atomic<std::uintptr_t> verified_graphics;
    if (verified_graphics != base) {
        try {
            if (!is_graphics(inspect_binary(module_path(graphics)))) return false;
            verified_graphics = base;
        } catch (...) { return false; }
    }
    GraphicsDevice device(base);
    return grow(stream, requested, device);
}

void start_pass(safetyhook::Context& context) {
    if (!field<int>(context.esp, 4)) pass_failed = false;
}

void replace_growth(safetyhook::Context& context) {
    auto& stream = *reinterpret_cast<Stream*>(context.ecx);
    if (grow_terrain(stream, context.edx)) {
        context.eax = 0;
        context.eip = executable_base + 0x4b0fee;
    } else {
        // The native early return restores callee-saved registers and FS:[0].
        // Neither the failed virtual call nor its PUSH has executed yet.
        context.edx = 0xffff;
        context.eip = executable_base + 0x4b0f7a;
    }
}

void finish_failed_entry(safetyhook::Context& context) {
    if ((context.eax & 0xffff) != 0xffff) return;
    const auto terrain = context.edi;
    const auto frame = field<std::int32_t>(context.ebp, -8);
    const auto type = field<int>(context.ebp, -0xc);
    const auto stride = field<int>(context.ebp, -4);
    const auto pending = field<std::uintptr_t>(terrain, 0x64) + stride;
    const auto entries = field<std::uintptr_t>(pending, 0x10);
    const auto bucket_offset = field<int>(context.ebp, -0x20);
    const auto frame_offset = field<int>(context.ebp, -0x24);
    const auto visibility = field<std::uintptr_t>(terrain, 0xf4) + stride;
    const auto data = field<const std::int32_t*>(visibility, 0x10);
    const auto count = field<std::uint32_t>(visibility, 4);
    const auto owners = field<std::uintptr_t>(terrain, 0xf8) + stride;
    const auto owner_data = field<const std::uintptr_t*>(owners, 0x10);
    for (auto index = field<int>(context.ebp, -0x14); index < field<int>(pending, 4); ++index) {
        const auto coordinate = field<std::uintptr_t>(entries, index * 4);
        const auto bucket = field<std::uint16_t>(coordinate, bucket_offset);
        // Vanilla can enqueue a coordinate twice. A later duplicate must not
        // invalidate the earlier successful assignment of that same object.
        if (field<std::int32_t>(coordinate, frame_offset) == frame && bucket < count
            && data[bucket] == frame && owner_data[bucket] == coordinate) continue;
        field<std::uint16_t>(coordinate, bucket_offset) = 0xffff;
        // Avoid both the current-frame and the previous-frame cache-hit path.
        field<std::int32_t>(coordinate, frame_offset) = -1;
    }
    field<std::uint16_t>(field<std::uintptr_t>(terrain, 0x20), type * 2) =
        visible_highwater({data, count}, frame);
    field<std::uint16_t>(field<std::uintptr_t>(terrain, 0x1c), type * 2) = 0;
    pass_failed = true;
    {
        std::scoped_lock lock(retry_mutex);
        retry.failed(now());
    }
    // Keep the successful prefix, then use native unlock, list clear and indices.
    context.ebx = type;
    context.esi = stride;
    context.eip = executable_base + 0x4b28b1;
}

void finish_pass(safetyhook::Context& context) {
    if (!field<int>(context.ebp, 8) && !pass_failed) {
        std::scoped_lock lock(retry_mutex);
        retry.clear();
    }
}

void after_frame(safetyhook::Context& context) {
    std::scoped_lock lock(retry_mutex);
    if (retry.take(now())) field<std::uint8_t>(context.esi, 0x229) = 1;
}

void reset_terrain(safetyhook::Context&) {
    std::scoped_lock lock(retry_mutex);
    retry.clear();
    pass_failed = false;
}
}

bool is_graphics(const BuildIdentity& identity) noexcept {
    return identity.machine == IMAGE_FILE_MACHINE_I386 && identity.age == 1
        && identity.sha256 == "d1addb9096cf9dd0f8f7d54c8f1a80f19b22e58b92c9af4089689e1500f036da"
        && identity.guid == "bd52ea04-7a13-4ba0-b95c-c7c0dce4a6f6";
}

ModuleCheck check(const BuildIdentity& identity) {
    if (!is_ee2024(identity)) return {Status::unsupported_build, "Unsupported terrain build"};
    try {
        const auto directory = std::filesystem::path(module_path()).parent_path();
        if (!is_graphics(inspect_binary(directory / L"d3dgl.dll")))
            return {Status::unsupported_build, "Unsupported terrain graphics binary"};
    } catch (...) { return {Status::unsupported_build, "Terrain graphics identity unavailable"}; }
    return {Status::ok, "Audited terrain growth and failure completion"};
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    executable_base = base;
    return {
        {"terrain_pending_begin", 0x4b26f0, {0x55,0x8b,0xec,0x83,0xec,0x24}, HookKind::mid_hook, reinterpret_cast<void*>(start_pass)},
        {"terrain_buffer_growth", 0x4b0fe8, {0x8b,0x01,0x52,0xff,0x50,0x10}, HookKind::mid_hook, reinterpret_cast<void*>(replace_growth)},
        {"terrain_bucket_result", 0x4b2856, {0x8b,0x5d,0xfc,0x0f,0xb7,0xd0}, HookKind::mid_hook, reinterpret_cast<void*>(finish_failed_entry)},
        {"terrain_pending_finish", 0x4b2926, {0xc7,0x87,0x38,0x01,0,0,0,0,0,0}, HookKind::mid_hook, reinterpret_cast<void*>(finish_pass)},
        {"terrain_retry_after_frame", 0x4b3dfc, {0x5e,0x8b,0xe5,0x5d,0xc3}, HookKind::mid_hook, reinterpret_cast<void*>(after_frame)},
        {"terrain_retry_reset", 0x4b1480, {0x55,0x8b,0xec,0x6a,0xff}, HookKind::mid_hook, reinterpret_cast<void*>(reset_terrain)}
    };
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

#ifdef RONFIXES_TESTING
void test_environment(Device* device, std::uint64_t (*clock)() noexcept) {
    simulated_device = device;
    simulated_clock = clock;
    std::scoped_lock lock(retry_mutex);
    retry.clear();
    pass_failed = false;
}
#endif
}
