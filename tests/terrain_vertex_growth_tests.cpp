#include "fixes/terrain_vertex_growth/recovery.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>

using namespace rf::terrain_vertex_growth;
namespace {
unsigned checks;
void require(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}

class SimulatedDevice final : public Device {
    struct Allocation { void* pointer{}; std::size_t bytes{}; bool gpu{}; };
    std::array<Allocation, 16> allocations_{};
    void remember(void* pointer, std::size_t bytes, bool gpu) noexcept {
        for (auto& allocation : allocations_) {
            if (!allocation.pointer) {
                allocation = {pointer, bytes, gpu};
                return;
            }
        }
        std::abort();
    }
    void discard(void* pointer, bool gpu) noexcept {
        for (auto& allocation : allocations_) {
            if (allocation.pointer == pointer && allocation.gpu == gpu) {
                if (!gpu) {
                    const auto* memory = static_cast<std::byte*>(pointer);
                    for (std::size_t i = 0; i != 16; ++i)
                        if (memory[allocation.bytes + i] != std::byte{0xa5}) std::abort();
                }
                std::free(pointer);
                allocation = {};
                return;
            }
        }
        std::abort();
    }
public:
    bool fail_allocate{}, fail_create{}, partial_create{};
    unsigned cpu_count{}, gpu_count{}, account_calls{}, create_calls{}, allocate_calls{};
    std::uint32_t bytes{};
    BufferDesc last_descriptor{};

    ~SimulatedDevice() override {
        if (cpu_count || gpu_count) std::abort();
    }
    std::byte* allocate(std::size_t count) noexcept override {
        ++allocate_calls;
        if (fail_allocate || count > std::numeric_limits<std::size_t>::max() - 16) return nullptr;
        auto* pointer = static_cast<std::byte*>(std::malloc(count + 16));
        if (!pointer) return nullptr;
        std::memset(pointer, 0xcc, count);
        std::memset(pointer + count, 0xa5, 16);
        remember(pointer, count, false);
        ++cpu_count;
        return pointer;
    }
    void free(std::byte* pointer) noexcept override {
        discard(pointer, false);
        --cpu_count;
    }
    bool create(const BufferDesc& descriptor, void*& buffer) noexcept override {
        ++create_calls;
        last_descriptor = descriptor;
        buffer = nullptr;
        if (fail_create && !partial_create) return false;
        buffer = std::malloc(1);
        if (!buffer) return false;
        remember(buffer, 1, true);
        ++gpu_count;
        return !fail_create;
    }
    void release(void* pointer) noexcept override {
        discard(pointer, true);
        --gpu_count;
    }
    void account(std::uint32_t old_bytes, std::uint32_t new_bytes) noexcept override {
        if (bytes != old_bytes) std::abort();
        bytes = new_bytes;
        ++account_calls;
    }
};

Stream initial_stream(SimulatedDevice& device, std::uint32_t capacity = 4,
                      std::uint32_t stride = 12, bool mapped = true) {
    Stream stream{};
    stream.stride = stride;
    stream.capacity = capacity;
    stream.length = capacity;
    stream.flags = 1;
    stream.usage = 2;
    stream.hint = 5;
    stream.last_size = capacity * stride;
    stream.descriptor = {(capacity * stride + 15u) & ~15u, 2, 1, 0x10000, 0, 0};
    stream.cpu = device.allocate(capacity * stride);
    require(stream.cpu != nullptr, "Initial CPU allocation");
    require(device.create(stream.descriptor, stream.gpu), "Initial GPU allocation");
    stream.mapped = mapped ? stream.cpu : nullptr;
    for (std::uint32_t i = 0; i != capacity * stride; ++i)
        stream.cpu[i] = static_cast<std::byte>(i % 251);
    device.bytes = stream.descriptor.byte_width;
    return stream;
}

void close_stream(Stream& stream, SimulatedDevice& device) {
    if (stream.cpu) device.free(stream.cpu);
    if (stream.gpu) device.release(stream.gpu);
    stream = {};
    device.bytes = 0;
}

auto snapshot(const Stream& stream) {
    std::array<std::byte, sizeof(Stream)> bytes{};
    std::memcpy(bytes.data(), &stream, bytes.size());
    return bytes;
}

void success_and_reuse() {
    for (bool mapped : {false, true}) {
        SimulatedDevice device;
        auto stream = initial_stream(device, 17, 3, mapped);
        auto* old_cpu = stream.cpu;
        auto* old_gpu = stream.gpu;
        require(grow(stream, 31, device), "Successful growth");
        require(stream.cpu != old_cpu && stream.gpu != old_gpu, "Replacement resources");
        require(stream.capacity == 31 && stream.length == 31, "New capacity and length");
        require(stream.mapped == (mapped ? stream.cpu : nullptr), "Mapped state preserved");
        require(device.cpu_count == 1 && device.gpu_count == 1, "Old resources released once");
        require(device.bytes == 96 && device.account_calls == 1, "Aligned byte accounting");
        require(stream.descriptor.usage == 2 && stream.descriptor.bind_flags == 1 &&
                stream.descriptor.cpu_access_flags == 0x10000, "Descriptor preserved");
        require(stream.force_discard && stream.needs_flush && stream.hint == 4 &&
                stream.offset == 0 && stream.last_size == 93, "Upload state replaced");
        for (unsigned i = 0; i != 51; ++i)
            require(stream.cpu[i] == static_cast<std::byte>(i % 251), "Existing logical bytes preserved");
        for (unsigned i = 51; i != 93; ++i)
            require(stream.cpu[i] == std::byte{0xcc}, "Alignment padding was not copied");
        auto* current_cpu = stream.cpu;
        auto* current_gpu = stream.gpu;
        require(grow(stream, 20, device), "Existing capacity reused");
        require(stream.cpu == current_cpu && stream.gpu == current_gpu &&
                stream.length == 20 && stream.capacity == 31, "Reuse retains capacity");
        require(device.account_calls == 1, "Reuse accounting unchanged");
        close_stream(stream, device);
        close_stream(stream, device);
        require(device.cpu_count == 0 && device.gpu_count == 0, "Final repeated cleanup");
    }
}

void allocation_failures() {
    for (unsigned failure = 0; failure != 3; ++failure) {
        SimulatedDevice device;
        auto stream = initial_stream(device);
        const auto before = snapshot(stream);
        device.fail_allocate = failure == 0;
        device.fail_create = failure != 0;
        device.partial_create = failure == 2;
        for (unsigned attempt = 0; attempt != 2; ++attempt) {
            require(!grow(stream, 8, device), "Controlled allocation failure");
            require(snapshot(stream) == before, "Failure preserves every stream field");
            require(device.cpu_count == 1 && device.gpu_count == 1 &&
                    device.bytes == 48 && device.account_calls == 0, "Failure retains owned resources");
        }
        device.fail_allocate = device.fail_create = device.partial_create = false;
        require(grow(stream, 8, device), "Successful retry after controlled failure");
        require(stream.capacity == 8 && device.cpu_count == 1 && device.gpu_count == 1,
                "Retry publishes one replacement");
        for (unsigned i = 0; i != 48; ++i)
            require(stream.cpu[i] == static_cast<std::byte>(i), "Retry preserves old data");
        close_stream(stream, device);
    }
}

void invalid_requests() {
    SimulatedDevice device;
    auto stream = initial_stream(device);
    for (const auto requested : {0u, std::numeric_limits<std::uint32_t>::max(),
                                 std::numeric_limits<std::uint32_t>::max() / 12}) {
        const auto before = snapshot(stream);
        require(!grow(stream, requested, device), "Invalid requested size rejected");
        require(snapshot(stream) == before, "Rejected size preserves stream");
    }
    const auto allocations = device.allocate_calls;
    stream.mapped = stream.cpu + 1;
    require(!grow(stream, 8, device), "Unsupported mapped offset rejected");
    stream.mapped = nullptr;
    stream.stride = 0;
    require(!grow(stream, 8, device), "Zero stride rejected");
    stream.stride = 12;
    stream.length = 5;
    require(!grow(stream, 8, device), "Inconsistent length rejected");
    require(device.allocate_calls == allocations, "Invalid streams allocate nothing");
    close_stream(stream, device);
}

void partial_progress_and_visibility() {
    SimulatedDevice device;
    auto stream = initial_stream(device, 50, 12);
    struct Coordinate { std::uint16_t bucket; std::int32_t frame; };
    std::array<Coordinate, 2> entries{{{0, 12}, {0xffff, -1}}};
    std::array<std::int32_t, 3> visibility{12, 12, 0};
    std::memcpy(stream.cpu, "DONE", 4);
    device.fail_create = true;
    require(!grow(stream, 75, device), "Failure after existing terrain progress");
    require(std::memcmp(stream.cpu, "DONE", 4) == 0, "Completed geometry retained");
    require(entries[0].bucket == 0 && entries[0].frame == 12 &&
            entries[1].bucket == 0xffff && entries[1].frame == -1, "Coordinate state retained");
    require(visible_highwater(visibility, 12) == 1, "Visible prefix bounds index construction");
    visibility = {0, 0, 0};
    require(visible_highwater(visibility, 12) == 0xffff, "Invisible bucket zero is empty");
    require(visible_highwater({}, 12) == 0xffff, "Empty visibility is empty");
    visibility = {12, 0, 12};
    require(visible_highwater(visibility, 12) == 2, "Highest visible bucket selected");
    device.fail_create = false;
    require(grow(stream, 75, device), "Partial progress can retry growth");
    require(std::memcmp(stream.cpu, "DONE", 4) == 0, "Retry retains completed geometry");
    close_stream(stream, device);
}

void retry_schedule() {
    Retry retry;
    require(!retry.take(100), "No retry without a failure");
    retry.failed(100);
    require(retry.pending && retry.due == 1100, "Failure schedules delayed retry");
    retry.failed(900);
    require(retry.due == 1100, "Repeated failure does not postpone existing retry");
    require(!retry.take(1099) && retry.take(1100), "Retry delay boundary");
    require(!retry.take(1100), "One request per due interval");
    retry.failed(1100);
    require(!retry.take(1101) && retry.take(2100), "Persistent failure gets a new bounded interval");
    retry.failed(2200);
    retry.clear();
    require(!retry.pending && !retry.take(5000), "Success or terrain reset cancels retry");
}
}

int main() {
    success_and_reuse();
    allocation_failures();
    invalid_requests();
    partial_progress_and_visibility();
    retry_schedule();
    std::printf("PASS terrain vertex growth: %u checks\n", checks);
}
