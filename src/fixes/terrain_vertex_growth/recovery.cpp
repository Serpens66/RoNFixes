#include "recovery.hpp"
#include <algorithm>
#include <cstring>
#include <limits>

namespace rf::terrain_vertex_growth {
bool grow(Stream& stream, std::uint32_t requested, Device& device) noexcept {
    constexpr auto max_bytes = std::numeric_limits<std::uint32_t>::max() - 15;
    constexpr auto max_vertices = static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max());
    if (!requested || requested > max_vertices || !stream.stride || !stream.capacity ||
        stream.capacity > max_vertices ||
        stream.length > stream.capacity || !stream.gpu || !stream.cpu ||
        (stream.mapped && stream.mapped != stream.cpu) ||
        stream.capacity > max_bytes / stream.stride || requested > max_bytes / stream.stride)
        return false;

    if (requested <= stream.capacity) {
        stream.length = requested;
        stream.force_discard = true;
        return true;
    }

    const auto old_logical = stream.capacity * stream.stride;
    const auto new_logical = requested * stream.stride;
    const auto old_bytes = (old_logical + 15u) & ~15u;
    auto descriptor = stream.descriptor;
    descriptor.byte_width = (new_logical + 15u) & ~15u;

    auto* replacement_cpu = device.allocate(new_logical);
    if (!replacement_cpu) return false;
    void* replacement_gpu{};
    if (!device.create(descriptor, replacement_gpu) || !replacement_gpu) {
        // A simulated or wrapped device may supply a partial resource on failure.
        if (replacement_gpu) device.release(replacement_gpu);
        device.free(replacement_cpu);
        return false;
    }
    // The CPU allocation has logical size. D3D's alignment bytes are not readable data.
    std::memcpy(replacement_cpu, stream.cpu, old_logical);
    auto* old_cpu = stream.cpu;
    auto* old_gpu = stream.gpu;
    const bool was_mapped = stream.mapped != nullptr;
    stream.gpu = replacement_gpu;
    stream.cpu = replacement_cpu;
    stream.mapped = was_mapped ? replacement_cpu : nullptr;
    stream.capacity = requested;
    stream.length = requested;
    stream.hint = 4;
    stream.offset = 0;
    stream.last_size = new_logical;
    stream.descriptor = descriptor;
    stream.force_discard = true;
    stream.needs_flush = true;
    device.free(old_cpu);
    device.release(old_gpu);
    device.account(old_bytes, descriptor.byte_width);
    return true;
}

std::uint16_t visible_highwater(std::span<const std::int32_t> visibility,
                                std::int32_t frame) noexcept {
    // ffff is the empty marker, so it cannot identify a drawable bucket.
    for (auto position = std::min<std::size_t>(visibility.size(), 0xffff); position != 0; --position) {
        if (visibility[position - 1] == frame)
            return static_cast<std::uint16_t>(position - 1);
    }
    return 0xffff;
}

void Retry::failed(std::uint64_t now) noexcept {
    if (!pending) due = now + 1000;
    pending = true;
}

bool Retry::take(std::uint64_t now) noexcept {
    if (!pending || now < due) return false;
    clear();
    return true;
}

void Retry::clear() noexcept {
    pending = false;
    due = 0;
}
}
