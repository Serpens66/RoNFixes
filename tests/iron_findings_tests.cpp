// Tests for the fixes that follow findings of Soul's IRoN project. Every case lays out the unmodified
// game file named on the command line in private memory, away from its preferred base, installs the
// hooks there and removes them again. Nothing is written to the game directory.
#include "fixes/capital_move_notice/module.hpp"
#include "fixes/display_mode_index/module.hpp"
#include "fixes/large_woods/module.hpp"
#include "fixes/missing_gather_target/module.hpp"
#include "fixes/multiplayer_boot_pending/module.hpp"
#include "fixes/multiplayer_drop_turn/module.hpp"
#include "fixes/multiplayer_lobby_window_guard/module.hpp"
#include "fixes/multiplayer_login_wait/module.hpp"
#include "fixes/multiplayer_package_guard/module.hpp"
#include "fixes/multiplayer_room_values/module.hpp"
#include "fixes/multiplayer_start_countdown/module.hpp"
#include "fixes/multiplayer_team_rules/module.hpp"
#include "fixes/nomad_attrition/module.hpp"
#include "fixes/offmap_lookup/module.hpp"
#include "fixes/persian_capitals/module.hpp"
#include "fixes/random_start_spread/module.hpp"
#include "fixes/recording_shutdown/module.hpp"
#include "fixes/replay_fast_read/module.hpp"
#include "fixes/single_collector/module.hpp"
#include "fixes/sound_path_lifetime/module.hpp"
#include "relocate_image.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {
using byte = unsigned char;
using Hooks = std::vector<rf::HookRequest>;
void check(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }
template<class T> std::uint32_t address(T* pointer) { return reinterpret_cast<std::uint32_t>(pointer); }

struct Image {
    byte* base{};
    std::size_t size{};
    explicit Image(const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        const std::vector<char> file{std::istreambuf_iterator<char>(input), {}};
        check(file.size() > 0x1000, "read " + path.string());
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data());
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(file.data() + dos->e_lfanew);
        size = nt->OptionalHeader.SizeOfImage;
        base = static_cast<byte*>(VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
        check(base, "allocate image");
        std::memcpy(base, file.data(), nt->OptionalHeader.SizeOfHeaders);
        const auto* section = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
            std::memcpy(base + section->VirtualAddress, file.data() + section->PointerToRawData,
                        std::min(section->SizeOfRawData, section->Misc.VirtualSize));
        test_image::relocate(base);
    }
    ~Image() { VirtualFree(base, 0, MEM_RELEASE); }
    template<class T> T& at(std::uint32_t rva) { return *reinterpret_cast<T*>(base + rva); }
    void code(std::uint32_t rva, std::initializer_list<byte> bytes) { std::copy(bytes.begin(), bytes.end(), base + rva); }
    void jump(std::uint32_t rva, void* target, byte opcode = 0xe9) {
        base[rva] = opcode;
        at<std::uint32_t>(rva + 1) = address(target) - address(base + rva + 5);
    }
    // Binds the C runtime functions of the image, for cases that run original code which calls them.
    std::map<std::string, void**> bind_runtime() {
        std::map<std::string, void**> slots;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const auto* library = &at<IMAGE_IMPORT_DESCRIPTOR>(nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
        for (; library->Name; ++library) {
            const std::string name = &at<char>(library->Name);
            if (!name.starts_with("api-ms-win-crt-") && name != "VCRUNTIME140.dll") continue;
            const auto module = LoadLibraryA(name.c_str());
            check(module, "load " + name);
            const auto* names = &at<std::uint32_t>(library->OriginalFirstThunk);
            auto* targets = &at<void*>(library->FirstThunk);
            for (; *names; ++names, ++targets) {
                if (*names & IMAGE_ORDINAL_FLAG32) continue;
                const char* function = &at<char>(*names + 2);
                *targets = reinterpret_cast<void*>(GetProcAddress(module, function));
                slots[function] = targets;
            }
        }
        return slots;
    }
};

// Installs, runs the body, removes, compares every byte, and checks that changed originals are refused.
void with_hooks(Image& image, const Hooks& hooks, const std::function<void()>& body) {
    rf::HookManager manager(image.base, image.size);
    std::vector<std::vector<byte>> before;
    for (const auto& hook : hooks) before.emplace_back(image.base + hook.rva, image.base + hook.rva + hook.expected.size());
    manager.install("case", hooks);
    for (std::size_t i = 0; i < hooks.size(); ++i)
        check(std::memcmp(image.base + hooks[i].rva, before[i].data(), before[i].size()) != 0, hooks[i].name + " installed");
    body();
    manager.remove("case");
    for (std::size_t i = 0; i < hooks.size(); ++i)
        check(std::memcmp(image.base + hooks[i].rva, before[i].data(), before[i].size()) == 0, hooks[i].name + " restored");
    for (const auto& hook : hooks) {
        image.base[hook.rva] ^= 1;
        bool refused = false;
        try { manager.install("case", hooks); } catch (const std::exception&) { refused = true; }
        image.base[hook.rva] ^= 1;
        check(refused && manager.count() == 0, hook.name + " refuses changed bytes");
    }
}

const rf::HookRequest& find(const Hooks& hooks, std::string_view name) {
    const auto it = std::ranges::find(hooks, name, &rf::HookRequest::name);
    check(it != hooks.end(), std::string(name));
    return *it;
}
void call(const Hooks& hooks, std::string_view name, safetyhook::Context& context) {
    reinterpret_cast<safetyhook::MidHookFn>(find(hooks, name).destination)(context);
}

int __fastcall yes(void*, void*) { return 1; }
std::array<int, 3> order_target;
void* order_table[0xc0 / 4];
void* unit_order[1]{order_table};
void* __fastcall fake_order(void*, void*) { return unit_order; }
int* __fastcall fake_target(void*, void*) { return order_target.data(); }

// GroupData::get_loc: leader position + stored group target - target of the leader's order.
void group_places(Image& image) {
    std::array<int, 2> world{4, 3};                     // path cells of 0x300 units
    image.at<int*>(0x8061d0) = world.data();
    image.jump(0x20b030, reinterpret_cast<void*>(fake_order));
    order_table[0xb8 / 4] = reinterpret_cast<void*>(fake_target);
    std::array<void*, 0xdc / 4> table{};
    table[0x18 / 4] = table[0xbc / 4] = table[0xd8 / 4] = reinterpret_cast<void*>(yes);
    std::array<std::uint32_t, 0x20> unit{};
    unit[0] = address(table.data());
    void* units[1]{unit.data()};
    image.at<void**>(0x80ab84) = image.at<void**>(0x80aec0) = units;
    std::vector<int> group(0x900 / 4);
    auto* bytes = reinterpret_cast<byte*>(group.data());
    const auto locate = reinterpret_cast<int (__fastcall*)(int*, void*, int*, int*, int*)>(image.base + 0x30e030);
    struct Place { int result, x, y; bool operator==(const Place&) const = default; };
    const auto place = [&](int leader_x, int leader_y, int target_x, int target_y, int step_x, int step_y) {
        group[3] = 1; bytes[0x49] = 1;                  // one member, named directly by the list
        unit[4] = static_cast<unsigned>(leader_x) ^ 0x63637u; unit[5] = static_cast<unsigned>(leader_y) ^ 0x63637u;
        group[6] = target_x; group[7] = target_y;
        order_target = {0, target_x + step_x, target_y + step_y};
        Place at{};
        at.result = locate(group.data(), nullptr, &at.x, &at.y, nullptr);
        check(group[6] == target_x && group[7] == target_y, "group target unchanged");
        return at;
    };
    constexpr int width = 4 * 0x300, height = 3 * 0x300;
    const auto every = [&](bool fixed) {
        int outside = 0;
        for (int x : {0, 700, width - 1}) for (int y : {0, 900, height - 1}) for (int tx : {-1, 0, 1500, width - 1})
            for (int ty : {0, 1200, height - 1}) for (int dx : {-200, 0, 200}) for (int dy : {-200, 0, 200}) {
                const auto distance = [](int a, int b) { return std::max(std::abs(a), std::abs(b)) + std::min(std::abs(a), std::abs(b)) / 2; };
                Place expected{0, x, y};
                if (tx >= 0) {
                    if (distance(x - tx, y - ty) <= 0x180) expected = {0, tx, ty};
                    else if (distance(dx, dy) <= 0x180) expected = {0, x - dx, y - dy};
                }
                const bool off = expected.x < 0 || expected.y < 0 || expected.x >= width || expected.y >= height;
                outside += off;
                if (off && fixed) expected = {0, x, y};
                check(place(x, y, tx, ty, dx, dy) == expected, "group place");
            }
        check(outside > 100, "places outside the map");
    };
    every(false);
    with_hooks(image, rf::offmap_lookup::hooks_at(address(image.base)), [&] {
        every(true);
        check(place(-50, height + 9, -1, 0, 0, 0) == Place{0, 0, height - 1}, "a leader outside is clamped");
        group[3] = 0; bytes[0x49] = 0;
        image.code(0x30ccb0, {0x83, 0xc8, 0xff, 0xc2, 4, 0});   // find_leader: none
        int x = -5, y = -6;
        check(locate(group.data(), nullptr, &x, &y, nullptr) == 1 && x == -5 && y == -6, "empty group stays native");
    });
}

void offmap(Image& image) {
    std::array<std::uint16_t, 12> terrain{};            // 4 x 3 cells
    terrain[0] = 0x20; terrain[11] = 0x20;              // water in two corners
    std::array<byte, 0x140> world{};
    *reinterpret_cast<int*>(&world[0x18]) = 4;
    *reinterpret_cast<int*>(&world[0x1c]) = 3;
    *reinterpret_cast<std::uint16_t**>(&world[0x138]) = terrain.data();
    image.at<byte*>(0x8061d0) = world.data();
    const auto lookup = reinterpret_cast<int (__stdcall*)(int, int, int, int)>(image.base + 0x209920);
    std::map<std::array<int, 4>, int> native;
    for (int a = 0; a < 12; ++a) for (int b = 0; b < 12; ++b) {
        const std::array<int, 4> key{a % 4, a / 4, b % 4, b / 4};
        native[key] = lookup(key[0], key[1], key[2], key[3]);
    }
    with_hooks(image, rf::offmap_lookup::hooks_at(address(image.base)), [&] {
        for (const auto& [k, result] : native) check(lookup(k[0], k[1], k[2], k[3]) == result, "inside the map stays native");
        for (int x : {-2000000, -1, 4, 2000000}) for (int y : {-2000000, -1, 3, 2000000})
            check(lookup(x, y, 1, 1) == native.at({x < 0 ? 0 : 3, y < 0 ? 0 : 2, 1, 1}), "outside uses the nearest cell");
    });
    group_places(image);
}

void gather(Image& image) {
    // Replace the body behind the overwritten entry: mov esp,ebp / pop ebp / mov eax,42 / ret 8.
    image.code(0x300b99, {0x8b, 0xe5, 0x5d, 0xb8, 42, 0, 0, 0, 0xc2, 8, 0});
    std::array<std::uintptr_t, 0x40> table{}, other_table{};
    table[0xb8 / 4] = address(image.base + 0x253790);
    std::array<std::uintptr_t, 8> building{}, typeless{}, derived{};
    building[0] = typeless[0] = address(table.data());
    derived[0] = address(other_table.data());
    building[6] = 1;
    std::array<void*, 4> list{building.data(), nullptr, typeless.data(), derived.data()};
    std::array<byte, 0x1c * 8> objects{};
    *reinterpret_cast<void***>(&objects[2 * 0x1c + 0x14]) = list.data();
    image.at<byte*>(0x80618c) = objects.data();
    std::array<byte, 0x80> group{};
    group[0x4a] = 2;
    const auto order = reinterpret_cast<int (__fastcall*)(void*, void*, int, int)>(image.base + 0x300b90);
    with_hooks(image, rf::missing_gather_target::hooks_at(address(image.base)), [&] {
        check(order(group.data(), nullptr, 0, 1) == 42 && order(group.data(), nullptr, 3, 1) == 42, "valid targets stay native");
        check(order(group.data(), nullptr, 1, 1) == 0, "empty slot");
        check(order(group.data(), nullptr, 2, 1) == 0, "building without type");
        check(order(group.data(), nullptr, -1, 1) == 0, "negative slot");
    });
}

int bonus, capital_city, capital_owner;
int __fastcall fake_bonus(void*, void*, int id) { check(id == 0x17, "two-capitals bonus"); return bonus; }
void __fastcall fake_capital(void*, void*, int* city, int* owner, int, int) { *city = capital_city; *owner = capital_owner; }

void persian(Image& image) {
    image.jump(0x2e1370, reinterpret_cast<void*>(fake_bonus));
    image.jump(0x2eb930, reinterpret_cast<void*>(fake_capital));
    const auto hooks = rf::persian_capitals::hooks_at(address(image.base));
    std::array<int, 4> leader{0, 0, 3, 0};
    for (int has : {0, 1}) for (int city : {-1, 5}) for (int owner : {3, 4}) {
        bonus = has; capital_city = city; capital_owner = owner;
        safetyhook::Context context{};
        context.esi = address(leader.data());
        call(hooks, "second_capital", context);
        const bool spared = has && city == 5 && owner == 3;
        check(context.eip == (spared ? address(image.base + 0x2dc797) : 0u), "exemption");
    }
    with_hooks(image, hooks, [] {});
}

void nomad(Image& image) {
    const auto hooks = rf::nomad_attrition::hooks_at(address(image.base));
    std::array<signed char, 0x60> city{};
    for (int owner = -1; owner < 9; ++owner) {
        for (int i = 0; i < 8; ++i) image.at<std::uint32_t>(0xa3a390 + i * 0x6eec) = 3;
        city[0x5e] = static_cast<signed char>(owner);
        safetyhook::Context context{};
        context.esi = address(city.data());
        call(hooks, "city_unit_stats", context);
        for (int i = 0; i < 8; ++i)
            check(image.at<std::uint32_t>(0xa3a390 + i * 0x6eec) == (i == owner ? 0x4000003u : 3u), "flag of the owner only");
    }
    with_hooks(image, hooks, [] {});
}

void notice(Image& image) {
    const auto hooks = rf::capital_move_notice::hooks_at(address(image.base));
    safetyhook::Context context{};
    context.eax = 0x100000;
    call(hooks, "capital_moved_text", context);
    check(context.eax == 0x1016bc && context.eip == address(image.base + 0x224aa2), "moved text");
    with_hooks(image, hooks, [] {});
}

int good_at[4][4];
int __stdcall fake_find(int x, int y, int, int want_index, int any) {
    check(want_index == 1 && any == 0 && x >= 0 && x < 4 && y >= 0 && y < 4, "resource lookup arguments");
    return good_at[y][x];
}

void collector(Image& image) {
    image.jump(0x25bec0, reinterpret_cast<void*>(fake_find));
    for (auto& row : good_at) std::ranges::fill(row, -1);
    good_at[1][1] = 7;
    good_at[2][2] = 8;
    std::vector<int> cells(64);
    for (int i = 0; i < 64; ++i) cells[i] = i;
    image.at<int*>(0x8ae5fc) = cells.data();
    std::array<byte, 0x40> world{};
    *reinterpret_cast<int*>(&world[0x18]) = *reinterpret_cast<int*>(&world[0x1c]) = 16;
    image.at<byte*>(0x8061d0) = world.data();
    image.at<int>(0x8be338) = 21; image.at<int>(0x8be340) = 69; image.at<int>(0x8be330 + 256) = 1000;
    image.at<signed char>(0x8b7e90 + 5) = 1;            // ring entry 5: one cell to the right
    const auto hooks = rf::single_collector::hooks_at(address(image.base));

    std::array<byte, 0xa0> self{}, other{};
    const auto place = [](auto& unit, int x, int y, short ring) {
        *reinterpret_cast<unsigned*>(&unit[0x10]) = static_cast<unsigned>(x * 64) ^ 0x63637u;
        *reinterpret_cast<unsigned*>(&unit[0x14]) = static_cast<unsigned>(y * 64) ^ 0x63637u;
        *reinterpret_cast<short*>(&unit[0x94]) = ring;
    };
    std::array<std::uint32_t, 16> frame{};
    const auto ebp = address(&frame[12]);
    frame[10] = address(self.data());                   // [ebp-8]
    frame[4] = address(other.data());                   // [ebp-0x20]
    const auto counted = [&](int ring, int distance, int threshold) {
        safetyhook::Context context{};
        context.ebp = ebp; context.esi = distance; context.eax = threshold; context.edx = 3;
        frame[9] = ring;                                // [ebp-0xc]
        call(hooks, "collector_count", context);
        const bool yes = context.edx == 4;
        check(context.eip == address(image.base + (yes ? 0x209827 : 0x20982f)), "count continuation");
        return yes;
    };
    const auto limit = [&] {
        int n = 0;
        for (safetyhook::Context c{};; ++n) {
            c.eax = n; call(hooks, "collector_radius", c);
            if (c.eip == address(image.base + 0x209858)) return n;
            check(c.eip == address(image.base + 0x209610), "search continuation");
        }
    };
    safetyhook::Context context{};
    call(hooks, "collector_begin", context);
    place(other, 4, 5, 0);
    check(limit() == 21 && !counted(3, 1536, 1536) && counted(3, 1535, 1536), "native rule without a resource");
    context.ebp = ebp; context.eax = 60; context.edi = 1; context.esi = 1;
    call(hooks, "collector_good_at_target", context);
    check(limit() == 69 && counted(3, 1536, 1536) && counted(40, 9999, 1536), "same resource counts at any distance");
    place(other, 3, 5, 5);
    check(counted(3, 1536, 1536), "ring offset selects the resource cell");
    place(other, 9, 9, 0);
    check(!counted(3, 1536, 1536) && !counted(40, 10, 1536) && counted(3, 10, 1536), "another resource keeps the distance rule");
    context.edi = 9; context.esi = 10;
    call(hooks, "collector_good_in_ring", context);
    check(counted(3, 1536, 1536), "ring lookup uses quarter cells");
    context.eax = static_cast<std::uint32_t>(-1);
    call(hooks, "collector_good_at_target", context);
    check(!counted(3, 1536, 1536), "no resource");
    with_hooks(image, hooks, [] {});
}

void random_starts(Image& image) {
    std::uint32_t state{};
    image.at<std::uint32_t*>(0x806184) = &state;
    const auto draw = reinterpret_cast<int (__fastcall*)(void*, void*, int, int)>(image.base + 0x639d70);
    const auto hooks = rf::random_start_spread::hooks_at(address(image.base));
    check(hooks.size() == 12, "draw sites");
    const auto roll = [&](bool fixed) {
        safetyhook::Context context{};
        context.eax = draw(&state, nullptr, 0, 0xffff);
        const auto advanced = state;
        if (fixed) call(hooks, "random_start_order", context);
        check(state == advanced && context.eax < 0xffff, "state unchanged and native range");
        return static_cast<int>(context.eax);
    };
    std::array<std::set<std::pair<int, int>>, 2> nations, bits;
    for (std::uint32_t i = 0; i < 60000; ++i) for (int fixed : {0, 1}) {
        state = i * 2654435761u;
        const int a = roll(fixed), b = roll(fixed);
        if (a % 24 != b % 24) nations[fixed].insert({a % 24, b % 24});
        bits[fixed].insert({a & 1, b & 1});
    }
    std::cout << "nation pairs: original " << nations[0].size() << ", fixed " << nations[1].size() << " of 552\n";
    check(nations[0].size() < 100 && nations[1].size() == 552 && bits[1].size() == 4, "spread");
    std::vector<std::uint32_t> frame(0x1400 / 4 + 4);
    state = 0x12345678;
    safetyhook::Context context{};
    context.ebp = address(frame.data()) + 0x1400;
    call(hooks, "random_color_seed", context);
    check(context.esi == state && frame[(0x1400 - 0x13e4) / 4] == state && context.eip == address(image.base + 0x18c2b0), "color seed");
    with_hooks(image, hooks, [] {});
}

void recording(Image& image) {
    const auto hooks = rf::recording_shutdown::hooks_at(address(image.base));
    safetyhook::Context context{};
    context.edi = 1;
    call(hooks, "mod_category_table", context);
    check(context.eip == 0, "table present");
    context.edi = 0;
    call(hooks, "mod_category_table", context);
    check(context.eip == address(image.base + 0x649203), "table gone");
    with_hooks(image, hooks, [] {});
}

void sound(Image& image) {
    const auto hooks = rf::sound_path_lifetime::requests();
    std::array<std::uint32_t, 0x14> sound{}, stranger{};
    std::array<std::uint32_t, 12> previous{}, next{};
    const auto play = [&](std::uint32_t path) {
        safetyhook::Context context{};
        context.edi = address(sound.data());
        context.eax = path;
        call(hooks, "sound_replace_path", context);
    };
    sound[0x10] = address(previous.data());
    previous[9] = address(sound.data());
    play(address(previous.data()));
    check(previous[9] == address(sound.data()), "same path");
    play(address(next.data()));
    check(previous[9] == 0, "old path detached");
    previous[9] = address(stranger.data());
    play(0);
    check(previous[9] == address(stranger.data()), "path already owned by another sound");
    sound[0x10] = 0;
    play(address(next.data()));
    with_hooks(image, hooks, [] {});
}

void display(Image& image) {
    using rf::display_mode_index::Mode;
    std::array<Mode, 3> modes{Mode{800, 600}, Mode{2560, 1440}, Mode{1920, 1080}};
    using rf::display_mode_index::choose;
    check(choose(modes, 2, 800, 600) == 2 && choose(modes, 3, 1920, 1080) == 2 && choose(modes, 9, 1, 1) == 1, "choice");
    const auto hooks = rf::display_mode_index::requests();
    std::array<std::uint32_t, 0x300 / 4> renderer{};
    std::array<std::int32_t, 4> frame{};
    const auto run = [&](int index, int count) {
        renderer[0x2d8 / 4] = count;
        renderer[0x2e4 / 4] = address(modes.data());
        frame[2] = index;
        safetyhook::Context context{};
        context.edi = address(renderer.data());
        context.ebp = address(frame.data());
        call(hooks, "display_mode_index", context);
        return frame[2];
    };
    for (int index : {-1, 0, 1, 2}) check(run(index, 3) == index, "valid and negative indices stay native");
    for (int index : {3, 500, 0x7fffffff}) check(run(index, 3) >= 0 && run(index, 3) < 3, "index inside the list");
    check(run(7, 0) == 7, "empty list");
    with_hooks(image, hooks, [] {});
}

void lobby(Image& image) {
    const auto hooks = rf::multiplayer_lobby_window_guard::hooks_at(address(image.base));
    std::uint32_t text = 0;
    safetyhook::Context context{};
    context.eax = address(&text);
    context.edx = 9;
    call(hooks, "lobby_player_name", context);
    check(context.eip == address(image.base + 0x1bd26d) && context.edx == 0, "nameless player");
    text = 1; context = {}; context.eax = address(&text);
    call(hooks, "lobby_player_name", context);
    check(context.eip == 0, "named player");
    for (const auto& [name, target] : {std::pair{"lobby_countdown_text", 0x1bc61au}, std::pair{"lobby_countdown_done", 0x1bc7a7u}}) {
        context = {};
        call(hooks, name, context);
        check(context.eip == address(image.base + target), "missing control");
        context = {}; context.eax = 1;
        call(hooks, name, context);
        check(context.eip == 0, "present control");
    }
    with_hooks(image, hooks, [] {});
}

int cleared_slot;
bool lobby_host;
void __fastcall clear_pending(void*, void*, int slot) { cleared_slot = slot; }
bool __fastcall is_host(void*, void*) { return lobby_host; }

void boot(Image& image) {
    // Runs the original decision of SetupWin::update_interface for one slot. The driver sets up its frame and registers;
    // the two exits return 1 (slot is evaluated) or 0 (slot is skipped).
    image.code(0x1b4a80, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x40, 0x56, 0x57, 0x8b, 0x75, 0x08, 0x8b, 0x4d, 0x10, 0x8b, 0x7d, 0x14,
                          0x8b, 0x45, 0x18, 0x89, 0x45, 0xec, 0x89, 0x4d, 0xf0});
    image.jump(0x1b4a9a, image.base + 0x1b4aa6);
    image.code(0x1b4b0c, {0xb8, 1, 0, 0, 0});
    image.jump(0x1b4b11, image.base + 0x1b4beb);
    image.code(0x1b4be9, {0x33, 0xc0, 0x5f, 0x5e, 0x8b, 0xe5, 0x5d, 0xc3});
    image.jump(0x1ae860, reinterpret_cast<void*>(clear_pending));
    void* table[5]{nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void*>(is_host)};
    void* network[1]{table};
    image.at<void*>(0xa335c8) = network;
    const auto decide = reinterpret_cast<int (__cdecl*)(byte*, int, byte*, int, void**)>(image.base + 0x1b4a80);
    const auto every_state = [&](bool fixed) {
        for (int slot = 0; slot < 8; ++slot) for (int type = 0; type < 12; ++type) for (int state = 0; state < 16; ++state) {
            const bool pending = state & 1, keep = state & 2, selected = state & 4;
            lobby_host = state & 8;
            std::vector<byte> window(0x3400), data(0x3b);
            std::array<int, 0x56c / 4> combo{};
            void* combos[1]{combo.data()};
            window[0x33ac + slot] = pending;
            data[0x34] = static_cast<byte>(type);
            combo[0x568 / 4] = selected;
            cleared_slot = -1;
            const bool native_clear = lobby_host && type == 0 && selected;
            const bool clears = pending && keep && (native_clear || (fixed && type == 7));
            check(decide(window.data(), keep, data.data(), slot + 8, combos) == (!pending || !keep || clears), "slot decision");
            check(cleared_slot == (clears ? slot : -1), "pending changes dropped only for that slot");
        }
    };
    every_state(false);
    with_hooks(image, rf::multiplayer_boot_pending::hooks_at(address(image.base)), [&] { every_state(true); });
    every_state(false);
}

void teams(Image& image) {
    const auto hooks = rf::multiplayer_team_rules::hooks_at(address(image.base));
    std::vector<byte> window(0x1f40, 0xa5);
    safetyhook::Context context{};
    context.edi = address(window.data());
    call(hooks, "lobby_ranked_flag", context);
    check(window[0x1f28] == 0 && std::ranges::count(window, 0xa5) == 0x1f3f, "only the flag changes");
    with_hooks(image, hooks, [] {});
}

void packages(Image& image) {
    // Bodies behind both entries: mov esp,ebx / pop ebx / mov eax,42 / ret 8 or 4.
    image.code(0x53fcd6, {0x8b, 0xe3, 0x5b, 0xb8, 42, 0, 0, 0, 0xc2, 8, 0});
    image.code(0x558c26, {0x8b, 0xe3, 0x5b, 0xb8, 42, 0, 0, 0, 0xc2, 4, 0});
    const auto package = reinterpret_cast<int (__stdcall*)(const byte*, int)>(image.base + 0x53fcd0);
    const auto vote = reinterpret_cast<int (__stdcall*)(const byte*)>(image.base + 0x558c20);
    with_hooks(image, rf::multiplayer_package_guard::hooks_at(address(image.base)), [&] {
        std::array<byte, 16> message{};
        for (int slot = -128; slot < 128; ++slot) for (int length : {-32768, -1, 0, 518, 32767}) {
            message[5] = static_cast<byte>(slot);
            const auto encoded = static_cast<short>(length);
            std::memcpy(&message[6], &encoded, 2);
            check(package(message.data(), 1) == (slot >= 0 && slot < 8 && length >= 0 ? 42 : 0), "package");
        }
        for (int slot = 0; slot < 256; ++slot) {
            message[1] = static_cast<byte>(slot);
            check(vote(message.data()) == (slot < 8 ? 42 : 0), "vote");
        }
        check(vote(nullptr) == 42, "null vote keeps its native check");
    });
}

Image* login_image;
void* login_callable[2];
const void* login_text;
bool login_fails_in_time;
int login_session;
int __fastcall session_status(void*, void*) { return login_session; }
void* login_service_table[8]{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void*>(session_status)};
void* login_service[1]{login_service_table};
void* __cdecl service() { return login_service; }
void __cdecl during_wait() {
    std::array<std::uint32_t, 10> error{};
    login_callable[0] = login_image->base + 0x73ed00;
    login_callable[1] = &login_text;
    error[9] = address(login_callable);
    reinterpret_cast<void (__fastcall*)(void*, void*, void*, void*)>(login_image->base + 0x19e860)(nullptr, nullptr, nullptr, error.data());
    check(login_callable[1] != &login_text, "ticket replaces the pointer");
    if (login_fails_in_time)
        reinterpret_cast<void (__fastcall*)(void*, void*, const void*)>(login_image->base + 0x5b110)(login_callable, nullptr, "now");
}

void login(Image& image) {
    login_image = &image;
    // wait: call during_wait / mov esp,ebp / pop ebp / ret. login: return. report: *captured = message.
    image.jump(0x19e2f5, reinterpret_cast<void*>(during_wait), 0xe8);
    image.code(0x19e2fa, {0x8b, 0xe5, 0x5d, 0xc3});
    image.code(0x19e865, {0x8b, 0xe5, 0x5d, 0xc2, 8, 0});
    image.code(0x5b119, {0x8b, 0x09, 0x89, 0x11, 0x5d, 0xc2, 4, 0});
    // ticket handler after its hooked start: byte [ecx+0x3d] = 1 / pop ebp / ret 4.
    image.code(0x62c12a, {0xc6, 0x41, 0x3d, 1, 0x5d, 0xc2, 4, 0});
    image.at<void*>(0x6c503c) = reinterpret_cast<void*>(service);
    const auto answer = reinterpret_cast<void (__fastcall*)(void*, void*, const int*)>(image.base + 0x62c120);
    const auto wait = reinterpret_cast<void (__fastcall*)(void*, void*)>(image.base + 0x19e2f0);
    const auto report = reinterpret_cast<void (__fastcall*)(void*, void*, const void*)>(image.base + 0x5b110);
    with_hooks(image, rf::multiplayer_login_wait::hooks_at(address(image.base)), [&] {
        login_fails_in_time = true;
        wait(nullptr, nullptr);
        check(login_text && !std::strcmp(static_cast<const char*>(login_text), "now"), "error during the wait arrives");
        login_text = nullptr;
        report(login_callable, nullptr, "late");
        check(!login_text, "late error dropped");
        void* first[2]{login_callable[0], login_callable[1]};
        login_fails_in_time = false;
        wait(nullptr, nullptr);
        check(first[1] != login_callable[1], "each wait has its own ticket");
        report(first, nullptr, "older");
        check(!login_text, "older ticket dropped");
        for (login_session = 0; login_session < 4; ++login_session) for (byte requested = 0; requested < 2; ++requested) {
            std::array<byte, 0x40> authentication{};
            authentication[0x3c] = requested;
            const int message[2]{1, 1};
            answer(authentication.data(), nullptr, message);
            check(authentication[0x3d] == (requested || login_session == 0), "only an unrequested answer during a login is ignored");
        }
    });
}

// Replaces the body behind an inline-hooked entry whose overwritten instructions pushed "extra" bytes after ebp.
void replace_body(Image& image, std::uint32_t rva, void* target) {
    image.code(rva, {0x8b, 0xe5, 0x5d});                // mov esp,ebp / pop ebp
    image.jump(rva + 3, target);
}

struct DropMatch {
    static constexpr int first = 90, end = 125, unknown = 0xfffffff;
    struct Fifo { int front, next, length, unread; };
    Image& image;
    std::vector<byte> game = std::vector<byte>(0x900);
    std::array<std::array<int, 3>, 8> drops{};
    std::array<int, 8> pendings{};
    int& turn;
    std::array<int, 8> left{};
    static inline DropMatch* current;

    explicit DropMatch(Image& target) : image(target), turn(target.at<int>(0xa8ff84)) {
        current = this;
        image.at<byte*>(0x8061ec) = game.data();
        image.at<void*>(0xaae41c + 0xc) = drops.data();
        image.at<void*>(0xaae400 + 0xc) = image.at<void*>(0xaae3e4 + 0xc) = pendings.data();
        image.at<int>(0xaae41c) = image.at<int>(0xaae400) = image.at<int>(0xaae3e4) = 0;
        for (int slot = 0; slot < 8; ++slot) std::memset(&fifo(slot), 0, 0x29f0);
        join(0);
        turn = first;
    }
    short& flags(int slot) { return *reinterpret_cast<short*>(&game[0x74 + 0x8c * slot]); }
    void*& peer(int slot) { return *reinterpret_cast<void**>(&game[0xc0 + 0x8c * slot]); }
    Fifo& fifo(int slot) { return image.at<Fifo>(0xa901a0 + 0x29f0 * slot); }
    int* package(int slot, int index) { return &image.at<int>(0xa901a0 + 0x29f0 * slot + 0x10 + 0x218 * (index % 20)); }
    int& count() { return image.at<int>(0xaae41c); }
    void join(int slot) { flags(slot) = 1; peer(slot) = &game[0]; }
    void give(int slot, int stamp) {
        auto& queue = fifo(slot);
        auto* entry = package(slot, queue.front + queue.length);
        entry[0] = stamp; entry[1] = slot; entry[2] = 1;
        ++queue.length; ++queue.unread;
    }
    void lose(int slot, int number) { peer(slot) = nullptr; drops[count()++] = {slot, number, 3}; }
    void head() {
        *reinterpret_cast<int*>(&game[0x550]) = turn * 3;   // frames run ahead of turns
        reinterpret_cast<void (__fastcall*)(void*, void*)>(image.base + 0x5598b0)(nullptr, nullptr);
    }
    // The part of the turn loop that runs one slot. False: waits for the package.
    bool run(int slot, int stamp) {
        if ((flags(slot) & 0x1d9) != 1) return true;
        auto& queue = fifo(slot);
        if (!queue.unread) return peer(slot) == nullptr;
        check(package(slot, queue.next)[0] == stamp, "the turn loop meets the package of its turn");
        package(slot, queue.next)[2] = 0;
        queue.next = (queue.next + 1) % 20;
        --queue.unread;
        for (; queue.length > 3; --queue.length) queue.front = (queue.front + 1) % 20;
        return true;
    }
};
void __fastcall fake_command(void*, void*, const void*, int) {}
void __fastcall fake_drop(void*, void*, int slot, int option) {
    check(option == 3, "drop option");
    DropMatch::current->left[slot] = DropMatch::current->turn;
    DropMatch::current->flags(slot) |= 0x10;
}

void drop_turn(Image& image) {
    image.jump(0x54bae0, reinterpret_cast<void*>(fake_command));
    image.jump(0x559500, reinterpret_cast<void*>(fake_drop));
    // One PC that holds the lost player's packages up to "have" and gets the rest up to "last" with the drop.
    const auto lost = [&](int have, int last, bool noted) {
        DropMatch match(image);
        match.join(2);
        for (int i = DropMatch::first; i <= have; ++i) match.give(2, i);
        while (match.turn < DropMatch::end) {
            match.head();
            const int stamp = match.turn++;
            if (match.run(2, stamp)) continue;
            for (int i = stamp; i <= last; ++i) match.give(2, i);
            match.lose(2, noted ? last : DropMatch::unknown);
            check(match.run(2, stamp), "goes on after the drop");
        }
        return match.left[2];
    };
    // The player resigned in "out"; this PC took "more" packages after it and lists the drop "later" turns after it.
    const auto resigned = [&](int out, int more, int later) {
        DropMatch match(image);
        match.join(2);
        for (int i = DropMatch::first; i <= out + more; ++i) match.give(2, i);
        while (match.turn < DropMatch::end) {
            match.head();
            const int stamp = match.turn++;
            match.run(2, stamp);
            if (stamp == out) match.flags(2) |= 0x40;
            if (stamp == out + later) match.lose(2, out + more);
        }
        return match.left[2];
    };
    for (int have : {98, 99, 100}) check(lost(have, 100, true) == have + 2, "the original drops at each PC's own next turn");
    check(lost(99, 100, false) == 0, "the original never drops a player without a number");
    with_hooks(image, rf::multiplayer_drop_turn::hooks_at(address(image.base)), [&] {
        for (int last : {98, 99, 100}) for (int have = 97; have <= last; ++have) for (bool noted : {true, false})
            check(lost(have, last, noted) == last + 3, "every PC drops three turns after the last package");
        for (int more : {0, 1, 2}) for (int later : {0, 1, 2})
            check(resigned(100, more, later) == 103, "after a resignation its turn counts");
        check(resigned(100, 2, 8) == 109, "a late drop of a resigned player is not delayed");
        {
            DropMatch match(image);                      // one entry due, another one kept back
            for (int slot : {2, 5, 6}) match.join(slot);
            match.turn = 100;
            match.lose(5, 90); match.lose(2, 99); match.lose(6, DropMatch::unknown);
            match.drops[3] = match.drops[1]; ++match.count();
            image.at<int>(0xaae3e4) = 1; match.pendings[0] = 6;   // the original is about to note this number
            match.head();
            check(match.left[5] == 100 && !match.left[2] && !match.left[6] && match.count() == 3, "only the due player leaves");
            check(match.drops[0] == std::array{2, 99, 3} && match.drops[1] == std::array{6, DropMatch::unknown, 3} &&
                  match.drops[2] == match.drops[0], "kept entries stay unchanged");
            match.turn = 102;
            match.head();
            check(match.left[2] == 102, "the kept player leaves later");
        }
        DropMatch match(image);
        match.join(3);
        const auto hooks = rf::multiplayer_drop_turn::hooks_at(address(image.base));
        int stranger{};
        std::array<signed char, 8> message{7};
        const auto refused = [&](int slot, void* sender) {
            message[5] = static_cast<signed char>(slot);
            safetyhook::Context context{};
            context.esi = address(message.data());
            context.eax = address(sender);
            call(hooks, "drop_turn_late_package", context);
            return context.eip == address(image.base + 0x5510fd);
        };
        check(!refused(3, &stranger), "a player who is not lost");
        match.lose(3, 99);
        check(refused(3, &stranger) && !refused(4, &stranger), "late package of a lost player");
        check(!refused(3, &match.game[0]), "a connected player resends it");
        match.count() = 0;
        image.at<int>(0xaae400) = 1; match.pendings[0] = 3;
        check(refused(3, &stranger), "vote still open");
    });
}

void room_values(Image& image) {
    image.bind_runtime();
    struct Row { const char* key; std::uint32_t table; int rows; };
    constexpr Row rows[]{{"map_style", 0xa7fc08, 27}, {"map_size", 0xa7fc98, 7}, {"teamstyle", 0xa7fb18, 9},
                         {"gamerules", 0xa7fb60, 5}, {"gamespeed", 0xa80278, 4}, {"cannontime", 0xa800d0, 6}};
    for (const auto& row : rows) image.at<int>(row.table + 4) = row.rows;
    std::array<char, 256> key{}, value{};
    std::array<std::uint32_t, 0x28> room{};
    room[0x84 / 4] = address(key.data()); room[0x88 / 4] = address(key.data() + key.size());
    room[0x90 / 4] = address(value.data());
    // The invitation calls from its own code: push [ebp+8] / call / pop ebp / ret 4.
    image.code(0x2aba20, {0x55, 0x8b, 0xec, 0xff, 0x75, 8});
    image.jump(0x2aba26, image.base + 0x6471c0, 0xe8);
    image.code(0x2aba2b, {0x5d, 0xc2, 4, 0});
    const auto from = [&](std::uint32_t rva, const char* name, int number) {
        strcpy_s(key.data(), key.size(), name);
        _itoa_s(number, value.data(), value.size(), 10);
        return reinterpret_cast<int (__fastcall*)(void*, void*, const char*)>(image.base + rva)(room.data(), nullptr, name);
    };
    constexpr std::uint32_t list = 0x6471c0, invitation = 0x2aba20;
    check(from(list, "map_style", 500) == 500 && from(list, "map_style", -3) == -3, "the original passes every number on");
    with_hooks(image, rf::multiplayer_room_values::hooks_at(address(image.base)), [&] {
        for (const auto& row : rows) for (int number = -3; number < row.rows + 3; ++number) {
            const bool known = number >= 0 && number < row.rows;
            check(from(list, row.key, number) == (known ? number : -1), "room list");
            const bool size = std::string_view(row.key) == "map_size";
            check(from(invitation, row.key, number) == (known || size ? number : 0), "invitation");
        }
        check(from(list, "players", 500) == 500, "other values stay native");
        strcpy_s(key.data(), key.size(), "other");
        check(reinterpret_cast<int (__fastcall*)(void*, void*, const char*)>(image.base + list)(room.data(), nullptr, "map_style") == -1,
              "missing value stays native");
    });
}

struct LobbyText {
    std::array<wchar_t, 8> text{};
    std::uint32_t length{}, capacity{7};
    LobbyText() = default;
    explicit LobbyText(const wchar_t* value) : length(static_cast<std::uint32_t>(std::wcslen(value))) { std::copy_n(value, length, text.data()); }
};
struct LobbyFixture {
    std::array<byte, 0x3b * 8 + 8> seats{};
    std::vector<byte> window = std::vector<byte>(0x3400);
    std::array<byte, 0x60> own{};
    std::array<void*, 12> network{};
    std::vector<int> sent;
    byte* seat(int slot) { return seats.data() + 0x3b * slot; }
    void sit(int slot, const wchar_t* id, byte ready) {
        const LobbyText text(id);
        std::memcpy(seat(slot), &text, sizeof text);
        for (int i = 0; i < 6; ++i) seat(slot)[0x34 + i] = static_cast<byte>(i ? 10 * slot + i : 0);
        seat(slot)[0x3a] = ready;
    }
    int& evaluated() { return *reinterpret_cast<int*>(&window[0x1f44]); }
};
LobbyFixture* lobby_fixture;
void* return_slot;
void __fastcall fake_send(byte* lobby, void*, int slot, int) { check(lobby == lobby_fixture->seats.data(), "lobby data"); lobby_fixture->sent.push_back(slot); }
void __fastcall fake_delete(void*, void*, LobbyText id) {
    for (int i = 0; i < 8; ++i) {
        auto* seat = lobby_fixture->seat(i);
        if (seat[0x34] || std::memcmp(seat, &id, id.length * 2)) continue;
        std::memset(seat, 0, 0x3b);
        seat[0x34] = 4;
        return;
    }
}

void countdown(Image& image) {
    void* table[5]{nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void*>(is_host)};
    LobbyFixture fixture;
    lobby_fixture = &fixture;
    fixture.network[0] = table;
    fixture.network[0x28 / 4] = fixture.own.data();
    image.at<void*>(0xa335c8) = fixture.network.data();
    image.at<void*>(0x80622c) = fixture.seats.data();
    image.at<void*>(0x8ab3a0) = fixture.window.data();
    replace_body(image, 0x54fde5, reinterpret_cast<void*>(fake_delete));
    image.jump(0x54ec40, reinterpret_cast<void*>(fake_send));
    // Entry at the host's own kick call: keep the return address aside, call from the original place, return.
    image.code(0x1ba7d0, {0x8f, 5});
    image.at<void*>(0x1ba7d2) = &return_slot;
    image.jump(0x1ba7d6, image.base + 0x1ba7e9);
    image.code(0x1ba7ee, {0xff, 0x35});
    image.at<void*>(0x1ba7f0) = &return_slot;
    image.code(0x1ba7f4, {0xc3});
    using Delete = void (__fastcall*)(void*, void*, LobbyText);
    const auto room = [&](byte ready) {
        for (int i = 0; i < 8; ++i) { std::memset(fixture.seat(i), 0, 0x3b); fixture.seat(i)[0x34] = 4; }
        fixture.sit(0, L"host", ready); fixture.sit(1, L"anna", 1); fixture.sit(3, L"bert", 1);
        fixture.sent.clear();
        fixture.evaluated() = 0;
    };
    const auto leave = [&](const wchar_t* id, bool kick = false) {
        reinterpret_cast<Delete>(image.base + (kick ? 0x1ba7d0 : 0x54fde0))(nullptr, nullptr, LobbyText(id));
        return fixture.seat(0)[0x3a];
    };
    lobby_host = true;
    room(5);
    check(leave(L"anna") == 5 && leave(L"bert", true) == 5 && fixture.seat(1)[0x34] == 4 && fixture.seat(3)[0x34] == 4, "the original counts on");
    with_hooks(image, rf::multiplayer_start_countdown::hooks_at(address(image.base)), [&] {
        for (int ready = 0; ready < 14; ++ready) {
            const bool counting = ready >= 2 && ready < 12;
            lobby_host = true; room(static_cast<byte>(ready));
            check(leave(L"anna") == (counting ? 1 : ready) && fixture.sent.size() == (counting ? 1u : 0u) && fixture.evaluated() == (counting ? 1 : 0), "host calls it off");
            room(static_cast<byte>(ready));
            check(leave(L"nobody") == ready && fixture.sent.empty(), "nobody left");
            check(leave(L"anna", true) == ready && fixture.sent.empty() && fixture.seat(1)[0x34] == 4, "own kick stays native");
            lobby_host = false; room(static_cast<byte>(ready));
            check(leave(L"anna") == ready && fixture.sent.empty(), "a guest leaves it to the host");
        }
    });

    // Guest "bert" takes back Ready after the host decided to start.
    const auto hooks = rf::multiplayer_start_countdown::hooks_at(address(image.base));
    const LobbyText own(L"bert");
    std::memcpy(&fixture.own[0x2c], &own, sizeof own);
    const auto update = [&](bool all_ready) {
        fixture.evaluated() = 0;
        safetyhook::Context context{};
        context.edi = fixture.seat(0)[0x3a];
        context.esi = address(fixture.window.data());
        call(hooks, "countdown_state", context);
        if (context.edi <= 1) return;
        context.eax = all_ready;
        call(hooks, "countdown_ready_result", context);
        check(context.eip == 0 && context.eax == static_cast<std::uint32_t>(all_ready), "native continuation");
    };
    const auto signal = [&](unsigned flags) {
        std::array<std::uint32_t, 12> peer{};
        peer[0x20 / 4] = flags;
        safetyhook::Context context{};
        context.eax = address(peer.data());
        call(hooks, "countdown_host_loads", context);
    };
    const auto too_late = [&](bool changed, unsigned sender) {
        room(1); update(false);
        room(2); update(true);
        fixture.seat(0)[0x3a] = 12;
        fixture.seat(3)[0x3a] = 0;
        if (changed) { fixture.seat(3)[0x35] = 99; fixture.window[0x33ac + 3] = 1; }
        update(false);
        check(fixture.sent.empty() && fixture.seat(3)[0x3a] == 0, "waits until the host loads");
        signal(sender);
    };
    too_late(false, 1);
    check(fixture.evaluated() == 1, "evaluates the lobby again");
    update(false);
    check(fixture.seat(3)[0x3a] == 1 && fixture.sent == std::vector{3} && fixture.evaluated() == 1, "follows the start");
    update(true); fixture.seat(3)[0x3a] = 0; update(false);
    check(fixture.seat(3)[0x3a] == 0, "only once per start");
    too_late(true, 1); update(false);
    check(fixture.seat(3)[0x35] == 31 && fixture.window[0x33ac + 3] == 0 && fixture.seat(3)[0x3a] == 0, "takes later choices back first");
    update(false);
    check(fixture.seat(3)[0x3a] == 1, "then follows");
    for (unsigned sender : {0u, 4u, 5u}) { too_late(false, sender); update(false); check(fixture.seat(3)[0x3a] == 0, "only the host's signal counts"); }
    too_late(false, 1); fixture.sit(1, L"carl", 1); update(false);
    check(fixture.seat(3)[0x3a] == 0, "never into another room");
    // The host answers the late message with 1 although it already loads. Its signal may come before or after that.
    for (const bool signal_first : {true, false}) {
        too_late(false, signal_first ? 1 : 0);
        fixture.seat(0)[0x3a] = 1;
        if (!signal_first) {
            update(false);
            check(fixture.seat(0)[0x3a] == 1 && fixture.sent.empty(), "a withdrawn start waits for the host's signal");
            signal(1);
            check(fixture.evaluated() == 1, "evaluates a withdrawn start again");
        }
        update(false);
        check(fixture.seat(0)[0x3a] == 12 && fixture.seat(3)[0x3a] == 1 && fixture.sent == std::vector{3}, "follows a host that already loads");
        fixture.seat(0)[0x3a] = 1; update(true);
        check(fixture.seat(0)[0x3a] == 12 && fixture.sent.size() == 1, "stays with the start");
    }
    too_late(false, 0); fixture.seat(0)[0x3a] = 1; update(false);
    fixture.seat(3)[0x3a] = 1; fixture.seat(0)[0x3a] = 2; update(true); signal(1); fixture.seat(0)[0x3a] = 1; update(false);
    check(fixture.seat(0)[0x3a] == 1 && fixture.sent.empty(), "a new countdown forgets a called off start");
    lobby_host = true; too_late(false, 1); update(false);
    check(fixture.seat(3)[0x3a] == 0, "the host never follows");
}

using Corner = std::pair<int, std::uint32_t>;           // part and address of the vertex
struct Uploaded { std::uint32_t vertices; std::vector<std::uint16_t> indices; };
std::map<std::uint32_t, Uploaded> uploaded;
std::vector<Corner> drawn;
int tree_calls, unbound;
struct ShadowCall { std::array<std::uint32_t, 3> data; int vertices, indices; };
std::vector<ShadowCall> shadow_calls;
int __fastcall unbind(void*, void*, void* buffer) { check(!buffer, "no buffer"); ++unbound; return 0; }

int __fastcall fake_trees(void*, void*, int* data) {
    ++tree_calls;
    const bool fresh = data[0x128 / 4] || data[0x12c / 4];
    for (int part = 0; part < 7; ++part) {
        auto* vertices = data + (0x3b4 + 0x20 * part) / 4;
        auto* indices = data + (0x504 + 0x1c * part) / 4;
        int& buffer = data[(0x494 + 8 * part + 4) / 4];
        if (!indices[1]) continue;
        auto& stored = uploaded[address(&buffer)];
        if (fresh || !buffer) {
            const auto* first = reinterpret_cast<const std::uint16_t*>(indices[4]);
            stored = {static_cast<std::uint32_t>(vertices[0]), {first, first + indices[1]}};
            buffer = 1;
        }
        check(vertices[1] <= 65536 && static_cast<int>(stored.indices.size()) == indices[1], "tree batch");
        for (auto index : stored.indices) {
            check(index < vertices[1], "vertex of this batch");
            drawn.emplace_back(part, stored.vertices + index * vertices[5] * 4u);
        }
    }
    data[0x128 / 4] = data[0x12c / 4] = 0;
    return 0;
}
int __fastcall fake_shadows(void*, void*, byte* data) {
    ShadowCall seen{};
    int** packets[]{reinterpret_cast<int**>(data + 0x0c), reinterpret_cast<int**>(data + 0x20), reinterpret_cast<int**>(data + 0x28)};
    auto* indices = *reinterpret_cast<int**>(data + 0x30);
    for (int i = 0; i < 3; ++i) { seen.data[i] = (*packets[i])[6]; seen.vertices = (*packets[i])[3]; }
    seen.indices = indices[3];
    shadow_calls.push_back(seen);
    if (data[0x92] & 4) { for (auto* packet : packets) (*packet)[3] = 0; indices[3] = 0; }
    return 0;
}

void woods(Image& image) {
    image.code(0x522359, {0x5d});                       // pop ebp
    image.jump(0x52235a, reinterpret_cast<void*>(fake_trees));
    replace_body(image, 0x523fd5, reinterpret_cast<void*>(fake_shadows));
    std::array<void*, 0x64 / 4> table{};
    table[0x60 / 4] = reinterpret_cast<void*>(unbind);
    void* card[1]{table.data()};
    image.at<void*>(0x80aeac) = card;
    const auto draw_trees = reinterpret_cast<int (__fastcall*)(void*, void*, int*)>(image.base + 0x522350);
    const auto draw_shadows = reinterpret_cast<int (__fastcall*)(void*, void*, byte*)>(image.base + 0x523fd0);
    with_hooks(image, rf::large_woods::hooks_at(address(image.base)), [&] {
        std::vector<int> data(0x848 / 4), other;
        std::vector<std::vector<std::uint16_t>> indices(7);
        std::vector<Corner> expected;
        // Trees with 5 to 24 corners each; every triangle stays inside its tree, as in the game.
        const auto plant = [&](int part, int total) {
            const int stride = 6 + part;
            const std::uint32_t start = 0x10000000u * (part + 1);
            auto* vertices = &data[(0x3b4 + 0x20 * part) / 4];
            indices[part].clear();
            for (int first = 0, tree = 0; first + 24 <= total; ++tree) {
                const int corners = 5 + tree * 7 % 20;
                for (int i = 2; i < corners; ++i) for (int corner : {0, i, i - 1}) {
                    indices[part].push_back(static_cast<std::uint16_t>(first + corner));
                    expected.emplace_back(part, start + (first + corner) * stride * 4u);
                }
                first += corners;
            }
            vertices[0] = static_cast<int>(start); vertices[1] = total; vertices[5] = stride;
            data[(0x504 + 0x1c * part) / 4 + 1] = static_cast<int>(indices[part].size());
            data[(0x504 + 0x1c * part) / 4 + 4] = static_cast<int>(address(indices[part].data()));
        };
        const auto draw = [&](std::vector<int>& target, int calls, const char* what) {
            drawn.clear(); tree_calls = 0;
            check(draw_trees(nullptr, nullptr, target.data()) == 0 && drawn == expected && tree_calls == calls, what);
        };
        for (int part = 0; part < 7; ++part) data[(0x494 + 8 * part) / 4] = 0x1234;   // class of the holder, always set
        data[0x128 / 4] = data[0x12c / 4] = 1;
        plant(0, 4000); plant(3, 60000);
        draw(data, 1, "small woods stay native");
        expected.clear(); data[0x128 / 4] = data[0x12c / 4] = 1;
        plant(0, 4000); plant(3, 200000); plant(5, 70000);
        draw(data, 7, "large woods");
        check(unbound == 1, "index buffer released once");
        draw(data, 7, "unchanged view uses the kept buffers");
        check(unbound == 1 && uploaded.size() == 9, "nothing uploaded again");
        other = data;
        for (int part = 0; part < 7; ++part) other[(0x494 + 8 * part + 4) / 4] = 0;
        draw(other, 7, "another detail level gets its own plan");
        draw(data, 7, "and back");
        expected.clear(); data[0x128 / 4] = data[0x12c / 4] = 1;
        plant(0, 4000); plant(3, 65536); plant(5, 100);
        draw(data, 1, "back to small woods");

        std::array<std::array<int, 8>, 4> packet{};
        std::array<byte, 0x94> list{};
        for (int i = 0; i < 4; ++i) *reinterpret_cast<int**>(&list[std::array{0x0c, 0x20, 0x28, 0x30}[i]]) = packet[i].data();
        const std::array sizes{12, 8, 4};
        for (int empties : {0, 4}) for (int shadows : {1, 4095, 4096, 8190, 8191, 20000}) {
            list[0x92] = static_cast<byte>(empties);
            for (int i = 0; i < 4; ++i) { packet[i][3] = i < 3 ? shadows * 4 : shadows * 6; packet[i][6] = 0x1000000 * (i + 1); }
            shadow_calls.clear();
            draw_shadows(nullptr, nullptr, list.data());
            int seen = 0;
            for (const auto& one : shadow_calls) {
                check(one.vertices <= 0x3fff && one.indices == one.vertices / 4 * 6, "shadow batch");
                for (int i = 0; i < 3; ++i) check(one.data[i] == 0x1000000u * (i + 1) + static_cast<unsigned>(seen * sizes[i]), "shadow data");
                seen += one.vertices;
            }
            check(seen == shadows * 4 && static_cast<int>(shadow_calls.size()) == (shadows + 4094) / 4095, "all shadows once");
            for (int i = 0; i < 4; ++i)
                check(packet[i][3] == (empties ? 0 : i < 3 ? shadows * 4 : shadows * 6) && packet[i][6] == 0x1000000 * (i + 1), "lists restored");
        }
    });
}

__declspec(naked) int __cdecl gzip_call(void*, void*, std::uintptr_t, std::uintptr_t, const void*) {
    __asm {
        mov ecx, dword ptr [esp + 8]
        mov edx, dword ptr [esp + 12]
        push dword ptr [esp + 20]
        push dword ptr [esp + 20]
        call dword ptr [esp + 12]
        add esp, 8
        ret
    }
}
std::size_t (__cdecl* real_fread)(void*, std::size_t, std::size_t, void*);
std::size_t bytes_read;
std::size_t __cdecl counted_fread(void* target, std::size_t size, std::size_t count, void* file) {
    const auto result = real_fread(target, size, count, file);
    bytes_read += result * size;
    return result;
}

void replay(Image& image) {
    auto runtime = image.bind_runtime();
    real_fread = reinterpret_cast<decltype(real_fread)>(*runtime.at("fread"));
    *runtime.at("fread") = reinterpret_cast<void*>(counted_fread);
    // A gzip file of stored blocks: no compressor needed, and the original reader checks length and checksum.
    std::vector<byte> content(90001), file{0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 0};
    std::uint32_t random = 12345, sum = ~0u;
    const auto roll = [&](std::uint32_t limit) { random = random * 1664525 + 1013904223; return (random >> 8) % limit; };
    for (auto& value : content) {
        value = static_cast<byte>(roll(256));
        sum ^= value;
        for (int i = 0; i < 8; ++i) sum = sum >> 1 ^ (sum & 1 ? 0xedb88320u : 0);
    }
    const auto put = [&](std::uint32_t value, int bytes) { for (int i = 0; i < bytes; ++i) file.push_back(static_cast<byte>(value >> 8 * i)); };
    for (std::size_t at = 0; at < content.size();) {
        const auto size = static_cast<std::uint32_t>(std::min<std::size_t>(content.size() - at, 7000));
        file.push_back(at + size == content.size());
        put(size, 2); put(~size, 2);
        file.insert(file.end(), content.begin() + at, content.begin() + at + size);
        at += size;
    }
    put(~sum, 4); put(static_cast<std::uint32_t>(content.size()), 4);
    const auto folder = std::filesystem::temp_directory_path();
    const auto packed = folder / ("ronfixes_replay_" + std::to_string(GetCurrentProcessId()) + ".gz");
    const auto plain = folder / ("ronfixes_replay_" + std::to_string(GetCurrentProcessId()) + ".bin");
    std::ofstream(packed, std::ios::binary).write(reinterpret_cast<const char*>(file.data()), file.size());
    std::ofstream(plain, std::ios::binary).write(reinterpret_cast<const char*>(content.data()), content.size());

    struct Step { int result, position, end; std::vector<byte> bytes; bool operator==(const Step&) const = default; };
    struct Reader {
        Image& image;
        int* stream;
        std::vector<Step> steps;
        Reader(Image& target, const std::filesystem::path& path) : image(target) {
            stream = reinterpret_cast<int*>(gzip_call(image.base + 0x108b00, const_cast<wchar_t*>(path.c_str()),
                                                      address(L"rb"), address("rb"), path.c_str()));
            check(stream, "open recording");
        }
        ~Reader() { gzip_call(image.base + 0x109090, stream, 0, 0, nullptr); }
        int seek(int offset, int origin) { return gzip_call(image.base + 0x1094b0, stream, static_cast<std::uintptr_t>(offset), origin, nullptr); }
        void note(int result, std::vector<byte> bytes = {}) {
            const int position = seek(0, 1);
            steps.push_back({result, position, stream[15], std::move(bytes)});
        }
        int read(int size) {
            std::vector<byte> bytes(static_cast<std::size_t>(size) + 1, 0xa5);
            const int result = gzip_call(image.base + 0x109140, stream, address(bytes.data()), size, nullptr);
            note(result, std::move(bytes));
            return result;
        }
        void move(int offset, int origin) { note(seek(offset, origin)); }
    };
    // The pattern of RecordGame::read_package: read the due time, step back until it is reached, then read the package.
    const auto play = [&](const std::filesystem::path& path) {
        Reader reader(image, path);
        for (int size = 1; reader.read(4) == 4; size = size * 5 % 611) {
            for (int wait = 0; wait < 3; ++wait) { reader.move(-4, 1); reader.read(4); }
            reader.read(4); reader.move(-8, 1); reader.read(8);
            reader.read(size);
        }
        reader.move(-4, 1); reader.read(4); reader.read(4);
        return std::move(reader.steps);
    };
    const auto wander = [&](const std::filesystem::path& path) {
        Reader reader(image, path);
        random = 777;
        for (int i = 0; i < 1500; ++i) switch (roll(8)) {
            case 0: case 1: case 2: reader.read(static_cast<int>(roll(12))); break;
            case 3: reader.read(static_cast<int>(roll(900))); break;
            case 4: case 5: reader.move(-static_cast<int>(roll(12)), 1); break;
            case 6: reader.move(static_cast<int>(roll(6)), 1); break;
            default: if (roll(12) == 0) reader.move(static_cast<int>(roll(90100)), 0); else reader.read(4);
        }
        reader.move(89990, 0); reader.read(20); reader.move(-3, 1); reader.read(2); reader.read(9); reader.move(-20, 1); reader.read(30);
        return std::move(reader.steps);
    };
    const auto all = [&] {
        bytes_read = 0;
        auto a = play(packed);
        const auto cost = bytes_read;
        return std::tuple{std::move(a), wander(packed), play(plain), wander(plain), cost};
    };
    const auto native = all();
    with_hooks(image, rf::replay_fast_read::hooks_at(address(image.base)), [&] {
        const auto fixed = all();
        check(std::get<0>(fixed) == std::get<0>(native), "playback pattern");
        check(std::get<1>(fixed) == std::get<1>(native), "free movement");
        check(std::get<2>(fixed) == std::get<2>(native) && std::get<3>(fixed) == std::get<3>(native), "uncompressed file");
        std::cout << "bytes read for " << file.size() << ": original " << std::get<4>(native) << ", fixed " << std::get<4>(fixed) << '\n';
        check(std::get<4>(fixed) == file.size() && std::get<4>(native) > 50 * file.size(), "unpacked once");
    });
    std::filesystem::remove(packed);
    std::filesystem::remove(plain);
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 3, "usage: RoNFixesIronFindingsTests <case> <game directory>");
        struct Case { void (*run)(Image&); const char* file = "riseofnations.exe"; };
        const std::map<std::string, Case> cases{
            {"offmap_lookup", {offmap}}, {"missing_gather_target", {gather}}, {"persian_capitals", {persian}},
            {"nomad_attrition", {nomad}}, {"capital_move_notice", {notice}}, {"single_collector", {collector}},
            {"random_start_spread", {random_starts}}, {"recording_shutdown", {recording}},
            {"sound_path_lifetime", {sound, "dssl.dll"}}, {"display_mode_index", {display, "d3dgl.dll"}},
            {"multiplayer_boot_pending", {boot}}, {"multiplayer_lobby_window_guard", {lobby}}, {"multiplayer_team_rules", {teams}},
            {"multiplayer_package_guard", {packages}}, {"multiplayer_login_wait", {login}},
            {"multiplayer_drop_turn", {drop_turn}}, {"multiplayer_room_values", {room_values}},
            {"multiplayer_start_countdown", {countdown}}, {"large_woods", {woods}}, {"replay_fast_read", {replay}}};
        const std::filesystem::path game(argv[2]);
        const auto& selected = cases.at(argv[1]);
        const auto identity = rf::inspect_binary(game / "riseofnations.exe");
        check(rf::offmap_lookup::check(identity).status == rf::Status::ok &&
              rf::offmap_lookup::check({}).status == rf::Status::unsupported_build, "build check");
        Image image(game / selected.file);
        selected.run(image);
        if (selected.run == sound) {
            check(rf::sound_path_lifetime::supported(rf::inspect_binary(game / "dssl.dll")) &&
                  !rf::sound_path_lifetime::supported(identity), "sound library identity");
            Image exe(game / "riseofnations.exe");
            void* unused = reinterpret_cast<void*>(sound);
            with_hooks(exe, rf::sound_path_lifetime::loader_requests(address(exe.base), unused, unused), [] {});
        }
        std::cout << "PASS " << argv[1] << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
