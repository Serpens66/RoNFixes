#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <stdexcept>

// Applies the PE base relocations of an image laid out from file (sections at their RVAs, preferred base
// in the header) to the address it was copied to, as the Windows loader does when it cannot use the
// preferred base. Hook tests then see the same absolute operands as the game under ASLR.
namespace test_image {
inline void relocate(unsigned char* image) {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(image + dos->e_lfanew);
    const auto delta = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image) - nt->OptionalHeader.ImageBase);
    const auto& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    if (!directory.VirtualAddress || !directory.Size) throw std::runtime_error("image has no relocations");
    std::uint32_t offset = 0;
    while (offset + sizeof(IMAGE_BASE_RELOCATION) <= directory.Size) {
        const auto* block = reinterpret_cast<const IMAGE_BASE_RELOCATION*>(image + directory.VirtualAddress + offset);
        if (block->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION)) break;
        const auto count = (block->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(WORD);
        const auto* entries = reinterpret_cast<const WORD*>(block + 1);
        for (std::size_t i = 0; i < count; ++i) {
            const auto type = entries[i] >> 12;
            if (type == IMAGE_REL_BASED_ABSOLUTE) continue;
            if (type != IMAGE_REL_BASED_HIGHLOW) throw std::runtime_error("unexpected relocation type");
            auto* target = image + block->VirtualAddress + (entries[i] & 0xfff);
            std::uint32_t value;
            std::memcpy(&value, target, 4);
            value += delta;
            std::memcpy(target, &value, 4);
        }
        offset += block->SizeOfBlock;
    }
    nt->OptionalHeader.ImageBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(image));
}
}
