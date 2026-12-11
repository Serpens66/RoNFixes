#include "core/platform.hpp"
#include "fixes/farther_zoom/module.hpp"
#include <windows.h>
#include <array>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
constexpr std::uint32_t zoom_out = 0x443fe0;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class T>
void write_field(std::uint8_t* image, std::size_t offset, const T& value) {
    std::memcpy(image + offset, &value, sizeof(value));
}

unsigned read_field(const std::uint8_t* image, std::size_t offset) {
    unsigned result;
    std::memcpy(&result, image + offset, sizeof(result));
    return result;
}
}

int wmain(int argc, wchar_t** argv) {
    try {
        require(argc == 2, "Expected the original EE 2024 executable");
        const auto file = rf::read_file(argv[1]);
        auto identity = rf::inspect_pe(file);
        identity.sha256 = rf::sha256(file);
        require(rf::farther_zoom::check(identity).status == rf::Status::ok, "Fixture identity rejected");
        const auto deleter = [](std::uint8_t* p) { VirtualFree(p, 0, MEM_RELEASE); };
        const std::unique_ptr<std::uint8_t, decltype(deleter)> image(
            static_cast<std::uint8_t*>(VirtualAlloc(nullptr, identity.image_size,
                                                   MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)),
            deleter);
        require(!!image, "Fixture allocation failed");
        auto* const code = image.get();
        constexpr std::size_t camera_file_offset = 0x4433e0;
        std::memcpy(code + zoom_out, file.data() + camera_file_offset, 0x72);

        // Only the two globals read by the native function need relocation in this fixture.
        alignas(4) std::array<std::uint8_t, 0x824> game{};
        alignas(4) std::array<std::uint8_t, 0x364> camera{};
        auto* game_ptr = game.data();
        auto* camera_ptr = camera.data();
        write_field(code, 0x8061e8, game_ptr);
        write_field(code, 0x806200, camera_ptr);
        write_field(code, zoom_out + 5, code + 0x8061e8);
        write_field(code, zoom_out + 16, code + 0x806200);
        const auto native_zoom = reinterpret_cast<void(__thiscall*)(void*, int)>(code + zoom_out);
        const auto target_after_zoom = [&](unsigned current, unsigned mode_bit, unsigned lock) {
            write_field(game.data(), 0x820, mode_bit);
            write_field(camera.data(), 0x294, current);
            write_field(camera.data(), 0x298, current);
            write_field(camera.data(), 0x360, lock);
            native_zoom(camera_ptr, 1);
            return read_field(camera.data(), 0x298);
        };
        FlushInstructionCache(GetCurrentProcess(), code + zoom_out, 0x72);
        require(target_after_zoom(4, 0, 0) == 4, "Original normal limit");
        rf::HookManager manager(code, identity.image_size);
        const auto hooks = rf::farther_zoom::hooks_at(reinterpret_cast<std::uintptr_t>(code));
        manager.install("farther_zoom", hooks);
        require(target_after_zoom(4, 0, 0) == 3, "Normal limit extends one step");
        require(target_after_zoom(3, 0, 0) == 3, "New limit stops further input");
        require(target_after_zoom(4, 0, 1) == 4, "Native zoom lock still applies");
        require(target_after_zoom(3, 0x10, 0) == 2, "Wider native mode retained");
        require(target_after_zoom(2, 0x10, 0) == 2, "Wider native mode retains limit");
        // The global NetSys pointer is non-null, as it is in a network session.
        write_field(code, 0xa335c8, game_ptr);
        require(target_after_zoom(4, 0, 0) == 3, "Network mode receives the same extra step");
        manager.remove("farther_zoom");
        require(target_after_zoom(4, 0, 0) == 4, "Removing hook restores original limit");
        std::cout << "PASS: native Camera::zoom_out, normal and wider limits, zoom lock and rollback\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
