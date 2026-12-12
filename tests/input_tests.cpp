#include "core/platform.hpp"
#include "fixes/input/module.hpp"
#include <array>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class T>
T& field(void* address, std::size_t offset) {
    return *reinterpret_cast<T*>(static_cast<std::byte*>(address) + offset);
}

const auto shift_hook = rf::input::shift_click_hooks({}).front();
const auto cancel_hook = rf::input::right_click_hooks({}).front();
const auto scale_hook = rf::input::drag_distance_hooks({}).front();

void test_callbacks() {
    std::vector<std::uint32_t> image(0xacd068 / 4);
    alignas(4) std::array<std::byte, 0xb4> options{};
    alignas(4) std::array<std::byte, 0x2f8> console{};
    alignas(4) std::array<std::byte, 0x368> graphics{};
    alignas(4) std::array<std::byte, 0x24> locals{};
    auto& preferences = field<unsigned>(image.data(), 0xacd064);
    field<void*>(image.data(), 0x806204) = options.data();
    field<void*>(image.data(), 0xa335a0) = graphics.data();
    auto& selecting_spot = field<int>(options.data(), 0x24);
    auto& option = field<unsigned>(options.data(), 0x7c);
    auto& building = field<int>(options.data(), 0xb0);
    auto& button = field<unsigned>(console.data(), 0x2dc);
    auto& clicking = field<int>(console.data(), 0x2f0);
    auto& suppression = field<int>(console.data(), 0x2f4);
    auto& height = field<int>(graphics.data(), 0x364);
    auto& scale_x = field<float>(graphics.data(), 0x350);
    auto& scale_y = field<float>(graphics.data(), 0x354);

    safetyhook::Context context{};
    context.ebx = reinterpret_cast<std::uintptr_t>(console.data());
    context.edi = context.ebx;
    context.ebp = reinterpret_cast<std::uintptr_t>(locals.data() + locals.size());
    const auto base = reinterpret_cast<std::uintptr_t>(image.data());
    const auto shift = reinterpret_cast<safetyhook::MidHookFn>(shift_hook.destination);
    const auto cancel = reinterpret_cast<safetyhook::MidHookFn>(cancel_hook.destination);
    const auto scale = reinterpret_cast<safetyhook::MidHookFn>(scale_hook.destination);

    for (const int active : {0, 1, 2}) {
        for (const unsigned command : {0u, 1u, 2u, 3u, 0xffffffffu}) {
            for (const int type : {-1, 0x1a1}) {
                selecting_spot = active;
                option = command;
                building = type;
                const bool expected_placement = active == 1 && command <= 2 && type >= 0;
                for (const bool held : {false, true}) {
                    rf::input::bind_test_input(base, held, true);
                    for (const unsigned buttons : {1u, 3u}) {
                        button = buttons;
                        suppression = 1;
                        shift(context);
                        require(suppression == !(expected_placement && held && buttons == 1),
                                "Shift click suppression changed outside the placement gesture");
                    }
                    for (const unsigned pref : {0u, 0x20u, 0x400u}) {
                        preferences = pref;
                        clicking = 0;
                        cancel(context);
                        require(clicking == (expected_placement && pref != 0x20u),
                                "Wrong right-button action while placing a building");
                    }
                }
            }
        }
    }

    auto& threshold = field<int>(locals.data(), 0);
    scale_x = scale_y = 1.0f;
    const auto check_scale = [&](int initial, int view_height, int expected) {
        height = view_height;
        threshold = initial;
        scale(context);
        require(threshold == expected, "Unexpected click/drag threshold");
    };
    check_scale(6, 1080, 6);
    check_scale(6, 1440, 8);
    check_scale(6, 2160, 12);
    check_scale(20, 2160, 40);
    check_scale(64, 1440, 85);
    check_scale(9, 1440, 12);
    check_scale(1, 240, 1);
    check_scale(6, 0, 6);
    check_scale(0, 2160, 0);
    check_scale(-1, 2160, -1);
    const auto maximum = (std::numeric_limits<int>::max)();
    check_scale(maximum, maximum, maximum);
    scale_y = 1.5f;
    check_scale(6, 2160, 6);
    scale_y = 1.0f;
    rf::input::bind_test_input(base, true, false);
    check_scale(6, 2160, 6);
    rf::input::bind_test_input(0, false, false);
}

void test_original_sites(const wchar_t* exe, const wchar_t* graphics) {
    const auto file = rf::read_file(exe);
    const auto identity = rf::inspect_binary(exe);
    require(rf::input::check(identity).status == rf::Status::ok, "Original EXE rejected");
    require(rf::is_ee2024_graphics(rf::inspect_binary(graphics)), "Original graphics DLL rejected");
    const auto release = [](std::uint8_t* address) { VirtualFree(address, 0, MEM_RELEASE); };
    const std::unique_ptr<std::uint8_t, decltype(release)> image(
        static_cast<std::uint8_t*>(VirtualAlloc(nullptr, identity.image_size, MEM_COMMIT | MEM_RESERVE,
                                               PAGE_EXECUTE_READWRITE)), release);
    require(!!image, "Could not allocate hook fixture");
    const std::array sites{shift_hook, cancel_hook, scale_hook};
    constexpr std::array<std::size_t, 3> file_offsets{0x3cd38c, 0x3cc990, 0x3ce584};
    for (std::size_t i = 0; i < sites.size(); ++i) {
        const auto& hook = sites[i];
        std::memcpy(image.get() + hook.rva, file.data() + file_offsets[i], hook.expected.size());
    }
    // Give each displaced instruction a callable prefix and return the
    // decision taken by its native comparison. Substitute a no-op for the
    // right-release coordinate conversion, which requires a loaded map.
    const std::uint8_t shift_prefix[]{0x53,0x8b,0x5c,0x24,0x08}; // preserve and set EBX
    const std::uint8_t right_prefix[]{0x57,0x8b,0x7c,0x24,0x08}; // preserve and set EDI
    const std::uint8_t scale_prefix[]{0x55,0x8b,0x6c,0x24,0x08,0x8b,0x44,0x24,0x0c}; // EBP, EAX
    const std::uint8_t shift_suffix[]{0x0f,0x94,0xc0,0x0f,0xb6,0xc0,0x5b,0xc3}; // zero
    const std::uint8_t right_suffix[]{0x0f,0x95,0xc0,0x0f,0xb6,0xc0,0x5f,0xc3}; // nonzero
    const std::uint8_t scale_suffix[]{0x0f,0x9f,0xc0,0x0f,0xb6,0xc0,0x5d,0xc3}; // greater
    auto* const code = image.get();
    std::memcpy(code + shift_hook.rva - sizeof(shift_prefix), shift_prefix, sizeof(shift_prefix));
    std::memcpy(code + shift_hook.rva + shift_hook.expected.size(), shift_suffix, sizeof(shift_suffix));
    std::memcpy(code + cancel_hook.rva - sizeof(right_prefix), right_prefix, sizeof(right_prefix));
    constexpr std::size_t right_compare_size = 7;
    std::memcpy(code + cancel_hook.rva + cancel_hook.expected.size(),
                file.data() + file_offsets[1] + cancel_hook.expected.size(), right_compare_size);
    std::memcpy(code + cancel_hook.rva + cancel_hook.expected.size() + right_compare_size,
                right_suffix, sizeof(right_suffix));
    code[0x474840] = 0xc3;
    std::memcpy(code + scale_hook.rva - sizeof(scale_prefix), scale_prefix, sizeof(scale_prefix));
    std::memcpy(code + scale_hook.rva + scale_hook.expected.size(), scale_suffix, sizeof(scale_suffix));
    require(FlushInstructionCache(GetCurrentProcess(), code, identity.image_size) != 0,
            "Could not flush native test stubs");

    alignas(4) std::array<std::byte, 0xb4> options{};
    alignas(4) std::array<std::byte, 0x2f8> console{};
    alignas(4) std::array<std::byte, 0x368> graph{};
    std::array<int, 9> frame{};
    field<void*>(code, 0x806204) = options.data();
    field<void*>(code, 0xa335a0) = graph.data();
    field<int>(options.data(), 0x24) = 1;
    field<int>(options.data(), 0xb0) = 0x1a1;
    field<unsigned>(console.data(), 0x2dc) = 1;
    field<int>(graph.data(), 0x364) = 2160;
    field<float>(graph.data(), 0x350) = field<float>(graph.data(), 0x354) = 1.0f;

    rf::input::bind_test_input(reinterpret_cast<std::uintptr_t>(code), true, true);
    const auto left = reinterpret_cast<int(__cdecl*)(void*)>(code + shift_hook.rva - sizeof(shift_prefix));
    const auto right = reinterpret_cast<int(__cdecl*)(void*)>(code + cancel_hook.rva - sizeof(right_prefix));
    const auto exceeds = reinterpret_cast<int(__cdecl*)(void*, int)>(code + scale_hook.rva - sizeof(scale_prefix));
    const auto compare_native_and_patched = [&](bool patched) {
        field<int>(console.data(), 0x2f4) = 1;
        require((left(console.data()) != 0) == patched, "Unexpected native left-release decision");
        field<int>(console.data(), 0x2f0) = 0;
        require((right(console.data()) != 0) == patched, "Unexpected native right-release decision");
        const int boundary = patched ? 12 : 6;
        for (const int delta : {-1, 0, 1}) {
            frame.front() = 6;
            require(exceeds(frame.data() + frame.size(), boundary + delta) == (delta > 0),
                    "Unexpected native distance decision at the threshold");
        }
    };
    compare_native_and_patched(false);
    rf::HookManager manager(code, identity.image_size);
    manager.validate(sites);
    for (const auto& site : sites) manager.install(site.name, std::span(&site, 1));
    require(manager.count() == sites.size(), "Input hooks did not install together");
    compare_native_and_patched(true);
    for (const auto& site : sites) {
        manager.remove(site.name);
        require(std::memcmp(image.get() + site.rva, site.expected.data(), site.expected.size()) == 0,
                "Rollback did not restore original bytes");
    }
    compare_native_and_patched(false);
    rf::input::bind_test_input(0, false, false);
}
}

int wmain(int argc, wchar_t** argv) {
    try {
        require(argc == 1 || argc == 3, "Pass both optional original game modules");
        test_callbacks();
        if (argc == 3) test_original_sites(argv[1], argv[2]);
        std::cout << "Input correction checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
