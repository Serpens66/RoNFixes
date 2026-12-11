#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace rf::terrain_vertex_growth {
struct BufferDesc {
    std::uint32_t byte_width, usage, bind_flags, cpu_access_flags, misc_flags, structure_stride;
};

struct Stream {
    std::uint32_t base_fields[5];
    void* gpu;
    std::byte* mapped;
    std::byte* cpu;
    std::uint32_t stride, length, capacity, flags, usage, hint, offset, last_size;
    BufferDesc descriptor;
    bool force_discard, needs_flush;
};

class Device {
public:
    virtual ~Device() = default;
    virtual std::byte* allocate(std::size_t bytes) noexcept = 0;
    virtual void free(std::byte* memory) noexcept = 0;
    virtual bool create(const BufferDesc& descriptor, void*& buffer) noexcept = 0;
    virtual void release(void* buffer) noexcept = 0;
    virtual void account(std::uint32_t old_bytes, std::uint32_t new_bytes) noexcept = 0;
};

bool grow(Stream& stream, std::uint32_t requested, Device& device) noexcept;
std::uint16_t visible_highwater(std::span<const std::int32_t> visibility,
                                std::int32_t frame) noexcept;

struct Retry {
    bool pending{};
    std::uint64_t due{};
    void failed(std::uint64_t now) noexcept;
    bool take(std::uint64_t now) noexcept;
    void clear() noexcept;
};
}
