#include "fixes/terrain_vertex_growth/module.hpp"
#include "core/config.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

using namespace rf::terrain_vertex_growth;

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::uint64_t clock_value;
std::uint64_t clock_now() noexcept { return clock_value; }

template<class T, std::size_t N>
void put(std::array<std::byte, N>& bytes, std::size_t offset, const T& value) {
    require(offset <= N && sizeof(value) <= N - offset, "Synthetic field outside record");
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

template<class T, std::size_t N>
T get(const std::array<std::byte, N>& bytes, std::size_t offset) {
    T value{};
    std::memcpy(&value, bytes.data() + offset, sizeof(value));
    return value;
}

template<class T>
std::uint32_t address(T* pointer) {
    static_assert(sizeof(pointer) == sizeof(std::uint32_t));
    return reinterpret_cast<std::uint32_t>(pointer);
}

class SimulatedDevice final : public Device {
    std::array<std::byte*, 8> allocations_{};
    std::array<void*, 8> buffers_{};
public:
    bool fail_create{};
    unsigned frees{}, releases{}, accounts{};
    std::uint32_t accounted_old{}, accounted_new{};

    ~SimulatedDevice() override {
        for (auto* memory : allocations_) std::free(memory);
        for (auto* buffer : buffers_) std::free(buffer);
    }
    std::byte* allocate(std::size_t bytes) noexcept override {
        for (auto& allocation : allocations_) {
            if (!allocation) {
                allocation = static_cast<std::byte*>(std::malloc(bytes));
                return allocation;
            }
        }
        return nullptr;
    }
    void free(std::byte* memory) noexcept override {
        for (auto& allocation : allocations_) {
            if (allocation == memory) {
                std::free(allocation);
                allocation = nullptr;
                ++frees;
                return;
            }
        }
        std::terminate();
    }
    bool create(const BufferDesc&, void*& output) noexcept override {
        output = nullptr;
        if (fail_create) return false;
        for (auto& buffer : buffers_) {
            if (!buffer) {
                buffer = std::malloc(1);
                output = buffer;
                return output != nullptr;
            }
        }
        return false;
    }
    void release(void* pointer) noexcept override {
        for (auto& buffer : buffers_) {
            if (buffer == pointer) {
                std::free(buffer);
                buffer = nullptr;
                ++releases;
                return;
            }
        }
        std::terminate();
    }
    void account(std::uint32_t old_bytes, std::uint32_t new_bytes) noexcept override {
        ++accounts;
        accounted_old = old_bytes;
        accounted_new = new_bytes;
    }
};

void invoke(const std::vector<rf::HookRequest>& requests, std::string_view name,
            safetyhook::Context& context) {
    const auto request = std::ranges::find(requests, name, &rf::HookRequest::name);
    require(request != requests.end(), "Expected terrain callback absent");
    reinterpret_cast<safetyhook::MidHookFn>(request->destination)(context);
}

struct TerrainFixture {
    alignas(4) std::array<std::byte, 0x140> terrain{};
    alignas(4) std::array<std::byte, 0x1c> pending{};
    alignas(4) std::array<std::byte, 0x1c> visibility{};
    alignas(4) std::array<std::byte, 0x1c> owners{};
    alignas(4) std::array<std::byte, 0x100> first{}, second{}, existing{};
    alignas(4) std::array<std::byte, 0x80> frame{};
    std::array<std::uint32_t, 2> entries{address(first.data()), address(second.data())};
    std::array<std::int32_t, 2> visible{12, 12};
    std::array<std::uint32_t, 2> owner_entries{address(first.data()), address(existing.data())};
    std::uint16_t high{2}, scan{3};

    TerrainFixture() {
        put(terrain, 0x64, address(pending.data()));
        put(terrain, 0xf4, address(visibility.data()));
        put(terrain, 0xf8, address(owners.data()));
        put(terrain, 0x20, address(&high));
        put(terrain, 0x1c, address(&scan));
        put(pending, 4, std::uint32_t{2});
        put(pending, 0x10, address(entries.data()));
        put(visibility, 4, std::uint32_t{2});
        put(visibility, 0x10, address(visible.data()));
        put(owners, 0x10, address(owner_entries.data()));
        put(first, 0x6c, std::int32_t{12});
        put(first, 0x78, std::uint16_t{0});
        put(second, 0x6c, std::int32_t{11});
        put(second, 0x78, std::uint16_t{1});
        put(frame, 0x40 - 8, std::int32_t{12});
        put(frame, 0x40 - 0xc, std::int32_t{0});
        put(frame, 0x40 - 4, std::int32_t{0});
        put(frame, 0x40 - 0x14, std::int32_t{1});
        put(frame, 0x40 - 0x20, std::int32_t{0x78});
        put(frame, 0x40 - 0x24, std::int32_t{0x6c});
        put(frame, 0x40 + 8, std::int32_t{0});
    }

    safetyhook::Context result_context() {
        safetyhook::Context context{};
        context.eax = 0xffff;
        context.edi = address(terrain.data());
        context.esi = address(second.data());
        context.ebp = address(frame.data() + 0x40);
        return context;
    }
};

void verify_graphics_identity() {
    rf::BuildIdentity identity{};
    identity.machine = IMAGE_FILE_MACHINE_I386;
    identity.age = 1;
    identity.sha256 = "d1addb9096cf9dd0f8f7d54c8f1a80f19b22e58b92c9af4089689e1500f036da";
    identity.guid = "bd52ea04-7a13-4ba0-b95c-c7c0dce4a6f6";
    require(is_graphics(identity), "Graphics identity rejected");
    ++identity.age;
    require(!is_graphics(identity), "Graphics age mismatch accepted");
    --identity.age;
    identity.guid[0] = '0';
    require(!is_graphics(identity), "Graphics GUID mismatch accepted");
    identity.guid[0] = 'b';
    identity.sha256[0] = '0';
    require(!is_graphics(identity), "Graphics hash mismatch accepted");
}

void verify_growth_callbacks(const std::vector<rf::HookRequest>& requests, std::uintptr_t base) {
    SimulatedDevice device;
    test_environment(&device, clock_now);
    Stream stream{};
    stream.stride = 12;
    stream.capacity = stream.length = 4;
    stream.descriptor = {48, 0, 1, 0, 0, 0};
    stream.cpu = device.allocate(48);
    require(stream.cpu != nullptr && device.create(stream.descriptor, stream.gpu), "Fixture allocation failed");
    stream.mapped = stream.cpu;
    std::memset(stream.cpu, 0x6b, 48);
    auto original = stream;
    device.fail_create = true;
    safetyhook::Context context{};
    context.ecx = address(&stream);
    context.edx = 8;
    invoke(requests, "terrain_buffer_growth", context);
    require(context.eip == base + 0x4b0f7a && context.edx == 0xffff, "Failed growth continuation");
    require(std::memcmp(&stream, &original, sizeof(stream)) == 0, "Failed growth changed old stream");
    require(device.frees == 1 && device.releases == 0 && device.accounts == 0, "Partial replacement leaked");
    device.fail_create = false;
    context.edx = 8;
    invoke(requests, "terrain_buffer_growth", context);
    require(context.eip == base + 0x4b0fee && context.eax == 0, "Successful growth continuation");
    require(stream.capacity == 8 && stream.length == 8 && stream.mapped == stream.cpu,
            "Successful growth fields differ");
    require(stream.cpu != original.cpu && stream.gpu != original.gpu, "Successful growth retained old allocation");
    require(std::all_of(stream.cpu, stream.cpu + 48, [](std::byte value) { return value == std::byte{0x6b}; }),
            "Successful growth lost geometry bytes");
    require(device.frees == 2 && device.releases == 1 && device.accounts == 1 &&
            device.accounted_old == 48 && device.accounted_new == 96, "Successful growth accounting");
    device.free(stream.cpu);
    device.release(stream.gpu);
    test_environment(nullptr, nullptr);
}

void verify_terrain_callbacks(const std::vector<rf::HookRequest>& requests, std::uintptr_t base) {
    SimulatedDevice device;
    test_environment(&device, clock_now);
    clock_value = 100;
    TerrainFixture fixture;
    const auto first_before = fixture.first;
    auto context = fixture.result_context();
    invoke(requests, "terrain_bucket_result", context);
    require(context.eip == base + 0x4b28b1 && context.ebx == 0 && context.esi == 0,
            "Failed entry did not reach native unlock");
    require(fixture.high == 1 && fixture.scan == 0, "Failed candidate leaked into bucket bounds");
    require(fixture.first == first_before, "Successful prefix changed");
    require(get<std::uint16_t>(fixture.second, 0x78) == 0xffff &&
            get<std::int32_t>(fixture.second, 0x6c) == -1, "Failed suffix remains cached");
    require(get<std::uint32_t>(fixture.pending, 4) == 2 && fixture.entries[0] == address(fixture.first.data()) &&
            fixture.entries[1] == address(fixture.second.data()), "Borrowed pending entries changed ownership");
    invoke(requests, "terrain_pending_finish", context);

    alignas(4) std::array<std::byte, 0x240> scene{};
    safetyhook::Context frame_context{};
    frame_context.esi = address(scene.data());
    clock_value = 1099;
    // Another failure during the same wait must keep the original deadline.
    auto repeated_failure = fixture.result_context();
    invoke(requests, "terrain_bucket_result", repeated_failure);
    invoke(requests, "terrain_retry_after_frame", frame_context);
    require(get<std::uint8_t>(scene, 0x229) == 0, "Retry requested before deadline");
    clock_value = 1100;
    invoke(requests, "terrain_retry_after_frame", frame_context);
    require(get<std::uint8_t>(scene, 0x229) == 1, "Stationary camera retry absent");
    put(scene, 0x229, std::uint8_t{0});
    clock_value = 4000;
    invoke(requests, "terrain_retry_after_frame", frame_context);
    require(get<std::uint8_t>(scene, 0x229) == 0, "Consumed retry repeated without failure");

    fixture.visible = {11, 11};
    context = fixture.result_context();
    invoke(requests, "terrain_bucket_result", context);
    require(fixture.high == 0xffff, "Empty visible set renders phantom bucket zero");
    invoke(requests, "terrain_retry_reset", context);
    clock_value = 6000;
    invoke(requests, "terrain_retry_after_frame", frame_context);
    require(get<std::uint8_t>(scene, 0x229) == 0, "Terrain reset retained retry");

    context = fixture.result_context();
    invoke(requests, "terrain_bucket_result", context);
    alignas(4) std::array<std::uint32_t, 2> arguments{};
    safetyhook::Context begin{};
    begin.esp = address(arguments.data());
    invoke(requests, "terrain_pending_begin", begin);
    invoke(requests, "terrain_pending_finish", context);
    clock_value = 8000;
    invoke(requests, "terrain_retry_after_frame", frame_context);
    require(get<std::uint8_t>(scene, 0x229) == 0, "Successful main pass retained retry");

    const auto second_before = fixture.second;
    context = fixture.result_context();
    context.eax = 2;
    context.eip = 123;
    invoke(requests, "terrain_bucket_result", context);
    require(context.eip == 123 && fixture.second == second_before, "Normal bucket result changed");

    TerrainFixture duplicate;
    duplicate.entries[1] = address(duplicate.first.data());
    const auto successful_duplicate = duplicate.first;
    context = duplicate.result_context();
    invoke(requests, "terrain_bucket_result", context);
    require(duplicate.first == successful_duplicate,
            "Duplicate suffix entry invalidated the successful prefix coordinate");
    require(duplicate.high == 1, "Duplicate suffix entry damaged visible bounds");

    TerrainFixture stale_owner;
    put(stale_owner.second, 0x6c, std::int32_t{12});
    put(stale_owner.second, 0x78, std::uint16_t{0});
    context = stale_owner.result_context();
    invoke(requests, "terrain_bucket_result", context);
    require(get<std::uint16_t>(stale_owner.second, 0x78) == 0xffff &&
            get<std::int32_t>(stale_owner.second, 0x6c) == -1,
            "Matching frame with another coordinate's bucket retained a stale owner");

    TerrainFixture fog;
    put(fog.first, 0x70, std::int32_t{12});
    put(fog.first, 0x7a, std::uint16_t{0});
    put(fog.second, 0x70, std::int32_t{11});
    put(fog.second, 0x7a, std::uint16_t{1});
    put(fog.frame, 0x40 - 0x20, std::int32_t{0x7a});
    put(fog.frame, 0x40 - 0x24, std::int32_t{0x70});
    const auto successful_fog = fog.first;
    context = fog.result_context();
    invoke(requests, "terrain_bucket_result", context);
    require(fog.first == successful_fog, "Fog failure changed successful prefix");
    require(get<std::uint16_t>(fog.second, 0x7a) == 0xffff &&
            get<std::int32_t>(fog.second, 0x70) == -1, "Fog suffix frame and bucket were not invalidated together");
    test_environment(nullptr, nullptr);
}

__declspec(noinline) void invoke_frame_epilogue(void (__cdecl* entry)(void*), void* scene) {
    std::uint32_t stack_before{}, stack_after{}, restored_esi{};
    __asm {
        mov stack_before, esp
        mov esi, 13579bdfh
        push scene
        call entry
        add esp, 4
        mov stack_after, esp
        mov restored_esi, esi
    }
    require(stack_before == stack_after, "Hooked frame epilogue changed caller stack");
    require(restored_esi == 0x13579bdf, "Hooked frame epilogue failed to restore ESI");
}

void verify_installation(const std::vector<rf::HookRequest>& requests, std::uint8_t* image, std::size_t size) {
    for (const auto& request : requests)
        std::memcpy(image + request.rva, request.expected.data(), request.expected.size());
    const auto require_originals = [&] {
        for (const auto& request : requests)
            require(std::memcmp(image + request.rva, request.expected.data(), request.expected.size()) == 0,
                    "Activation rollback left modified instruction bytes");
    };
    rf::HookManager manager(image, size);
    for (std::size_t fail_index = 0; fail_index < requests.size(); ++fail_index) {
        bool rejected{};
        try { manager.install_test_failure("terrain_vertex_growth", requests, fail_index); }
        catch (const std::runtime_error&) { rejected = true; }
        require(rejected && manager.count() == 0, "Injected activation failure retained active hooks");
        require_originals();
    }
    manager.install("terrain_vertex_growth", requests);
    require(manager.count() == requests.size(), "Combined terrain installation incomplete");

    // This small synthetic function reaches the installed frame hook with the
    // same saved ESI and EBP arrangement as the audited frame completion path.
    std::array<std::uint8_t, 12> entry_code{
        0x55, 0x8b, 0xec, 0x56, 0x8b, 0x75, 0x08, 0xe9, 0, 0, 0, 0};
    const auto relative_target = static_cast<std::int32_t>(0x4b3dfc - (0x1000 + entry_code.size()));
    std::memcpy(entry_code.data() + 8, &relative_target, sizeof(relative_target));
    std::memcpy(image + 0x1000, entry_code.data(), entry_code.size());
    require(FlushInstructionCache(GetCurrentProcess(), image + 0x1000, entry_code.size()) != 0,
            "Synthetic frame instruction cache flush failed");
    const auto native_entry = reinterpret_cast<void (__cdecl*)(void*)>(image + 0x1000);
    SimulatedDevice device;
    test_environment(&device, clock_now);
    clock_value = 0;
    TerrainFixture fixture;
    auto failure = fixture.result_context();
    invoke(requests, "terrain_bucket_result", failure);
    alignas(4) std::array<std::byte, 0x240> scene{};
    clock_value = 1000;
    invoke_frame_epilogue(native_entry, scene.data());
    require(get<std::uint8_t>(scene, 0x229) == 1, "Installed frame hook did not request retry");
    put(scene, 0x229, std::uint8_t{0});
    clock_value = 5000;
    invoke_frame_epilogue(native_entry, scene.data());
    require(get<std::uint8_t>(scene, 0x229) == 0, "Installed frame hook repeated consumed retry");
    test_environment(nullptr, nullptr);

    manager.remove("terrain_vertex_growth");
    require(manager.count() == 0, "Combined terrain removal incomplete");
    require_originals();
}
}

int main() {
    try {
        constexpr std::size_t image_size = 0x500000;
        const auto free_image = [](std::uint8_t* image) { if (image) VirtualFree(image, 0, MEM_RELEASE); };
        std::unique_ptr<std::uint8_t, decltype(free_image)> image(
            static_cast<std::uint8_t*>(VirtualAlloc(nullptr, image_size, MEM_COMMIT | MEM_RESERVE,
                                                   PAGE_EXECUTE_READWRITE)), free_image);
        require(image != nullptr, "Synthetic executable allocation failed");
        const auto base = reinterpret_cast<std::uintptr_t>(image.get());
        const auto requests = hooks_at(base);
        require(!rf::Config{}.enabled("terrain_vertex_growth"), "Terrain recovery enabled by default");
        verify_graphics_identity();
        verify_growth_callbacks(requests, base);
        verify_terrain_callbacks(requests, base);
        verify_installation(requests, image.get(), image_size);
        std::cout << "PASS: terrain growth callbacks, partial progress, retries, identity and installation rollback\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
