// Tests for the fixes that follow findings of Soul's IRoN project. Every case lays out the unmodified
// game file named on the command line in private memory, away from its preferred base, installs the
// hooks there and removes them again. Nothing is written to the game directory.
#include "fixes/capital_move_notice/module.hpp"
#include "fixes/display_mode_index/module.hpp"
#include "fixes/missing_gather_target/module.hpp"
#include "fixes/multiplayer_boot_pending/module.hpp"
#include "fixes/multiplayer_lobby_window_guard/module.hpp"
#include "fixes/multiplayer_login_wait/module.hpp"
#include "fixes/multiplayer_package_guard/module.hpp"
#include "fixes/multiplayer_team_rules/module.hpp"
#include "fixes/nomad_attrition/module.hpp"
#include "fixes/offmap_lookup/module.hpp"
#include "fixes/persian_capitals/module.hpp"
#include "fixes/random_start_spread/module.hpp"
#include "fixes/recording_shutdown/module.hpp"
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
            {"multiplayer_package_guard", {packages}}, {"multiplayer_login_wait", {login}}};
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
