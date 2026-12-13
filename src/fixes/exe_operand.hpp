#pragma once
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

// riseofnations.exe (EE 2024) is linked with DYNAMIC_BASE and a relocation table, so Windows may load it
// away from its preferred base 0x400000 and then rewrites every absolute address embedded in the code.
// Audited instruction bytes that contain such an address must therefore be compared with the relocated
// value, the same way multiplayer_start_attempt and multiplayer_connection_deadline do it.
namespace rf::exe_operand {
inline constexpr std::uint32_t preferred_base = 0x400000;

// Writes the address that the preferred-base VA has in the module loaded at base into bytes[offset..+4].
inline std::vector<std::uint8_t> with_address(std::vector<std::uint8_t> bytes, std::size_t offset, std::uintptr_t base,
                                              std::uint32_t preferred_va) {
    if (offset + sizeof(std::uint32_t) > bytes.size()) throw std::logic_error("operand outside the audited bytes");
    const auto relocated = static_cast<std::uint32_t>(base + (preferred_va - preferred_base));
    std::memcpy(bytes.data() + offset, &relocated, sizeof relocated);
    return bytes;
}
}
