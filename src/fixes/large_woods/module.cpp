#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <algorithm>
#include <array>
#include <climits>
#include <cstring>

// The game draws all trees of a view and all of their shadows in one call each (EE 2024 EXE). Large woods on a large
// screen at the farthest zoom exceed two limits:
// - Shadows (DecalFlushMethod::execute) have four corners each and pass through a d3dgl.dll buffer of 0x3fff vertices.
//   From shadow 4096 on, the library reports "vertex batch too large" and the game ends.
// - Trees (TreeFlushMethod::execute) use 16-bit indices. Behind vertex 65535 the numbers start again at 0 and triangles
//   connect corners of different trees.
// Such a view is drawn in several calls of the original function, in the original order. Smaller views stay native.
// Found, measured and first fixed by Soul (soul-builds) in IRoN / RoN-Fix (MIT, treefix.c); the split follows that code.
namespace rf::large_woods {
namespace {
using byte = unsigned char;
constexpr int parts = 7;                    // vertex and index lists, one per texture
constexpr int most_pieces = 16;
constexpr std::size_t tree_data_size = 0x848;
constexpr int index_reach = 65536;
constexpr int buffer_vertices = 0x3fff;
constexpr int shadows_per_call = buffer_vertices / 4;
constexpr std::uint32_t card_rva = 0x80aeac;   // the_card.gs_card
// RTreeData
constexpr int last_tick = 0x104, kept_cells = 0x10c, cells = 0x124, new_vertices = 0x128, new_indices = 0x12c;
constexpr int buffers = 0x494, buffers_end = 0x504;   // 14 holders (seven vertex, seven index buffers): class, buffer

using Execute = int (__fastcall*)(void*, void*, byte*);
Execute original_trees{}, original_shadows{};
std::uintptr_t image_base;
multiplayer_event_log::Budget wood_log{4};

struct Piece { int first_vertex, vertices, first_index, indices; };
struct Part { int vertices{}, indices{}, count{}; std::array<Piece, most_pieces> pieces{}; };
std::array<Part, parts> plan;
alignas(16) std::array<std::array<byte, tree_data_size>, most_pieces> copies;   // each keeps its own GPU buffers
std::vector<std::uint16_t> renumbered;
const byte* planned_for{};                  // the game has one tree data object per detail level

int& value(byte* data, int offset) { return *reinterpret_cast<int*>(data + offset); }
int* vertex_list(byte* data, int part) { return &value(data, 0x3b4 + 0x20 * part); }   // [0] data, [1] count, [5] dwords per vertex
int* index_list(byte* data, int part) { return &value(data, 0x504 + 0x1c * part); }    // [1] count, [4] 16-bit indices

void release_index_buffer() {
    // A bound index buffer must not be refilled. This also draws what is still waiting.
    auto* card = *reinterpret_cast<void**>(image_base + card_rva);
    if (card) reinterpret_cast<int (__thiscall*)(void*, void*)>((*reinterpret_cast<void***>(card))[0x60 / 4])(card, nullptr);
}

// Neighbouring indices are always less than 32768 apart, which restores their lost upper half.
bool split(Part& part, const std::uint16_t* index, int indices, int vertices) {
    part = {};
    if (!index || indices < 3 || indices % 3) return false;
    int current = 0, low = 0, high = 0, start = 0;
    const auto close = [&](int end) {
        if (part.count == most_pieces) return false;
        part.pieces[part.count++] = {low, high - low + 1, start, end - start};
        return true;
    };
    for (int i = 0; i < indices; i += 3) {
        int a = INT_MAX, b = -1;
        for (int j = 0; j < 3; ++j) {
            current += static_cast<std::int16_t>(static_cast<std::uint16_t>(index[i + j] - static_cast<std::uint16_t>(current)));
            if (current < 0 || current >= vertices) return false;
            a = std::min(a, current);
            b = std::max(b, current);
        }
        if (i == start) { low = a; high = b; continue; }
        if (std::max(b, high) - std::min(a, low) < index_reach) { low = std::min(a, low); high = std::max(b, high); continue; }
        if (!close(i)) return false;
        start = i; low = a; high = b;
    }
    if (!close(indices)) return false;
    part.vertices = vertices;
    part.indices = indices;
    return true;
}

bool prepare(byte* data) {
    if (value(data, cells) < value(data, kept_cells)) {   // the original does the same before drawing
        value(data, new_vertices) = value(data, new_indices) = 1;
        value(data, kept_cells) = value(data, cells);
    }
    bool fresh = value(data, new_indices) != 0 || planned_for != data;
    for (int i = 0; i < parts; ++i) {
        const int indices = index_list(data, i)[1];
        fresh |= plan[i].indices != indices || (indices && plan[i].vertices != vertex_list(data, i)[1]);
    }
    planned_for = data;
    if (!fresh) return true;
    value(data, new_vertices) = value(data, new_indices) = 1;
    for (int i = 0; i < parts; ++i) {
        const auto* vertices = vertex_list(data, i);
        const auto* indices = index_list(data, i);
        plan[i] = {};
        if (indices[1] && !split(plan[i], reinterpret_cast<const std::uint16_t*>(indices[4]), indices[1], vertices[1])) return false;
    }
    return true;
}

byte* piece_copy(int number, const byte* data) {
    auto* copy = copies[number].data();
    const bool first = value(copy, buffers) == 0;
    std::memcpy(copy, data, buffers);
    if (first) {
        std::memcpy(copy + buffers, data + buffers, buffers_end - buffers);
        for (int offset = buffers; offset < buffers_end; offset += 8) value(copy, offset + 4) = 0;   // created on first use
    }
    std::memcpy(copy + buffers_end, data + buffers_end, tree_data_size - buffers_end);
    return copy;
}

int __fastcall draw_trees(void* method, void*, byte* data) {
    int most = 0;
    for (int i = 0; i < parts; ++i) if (index_list(data, i)[1]) most = std::max(most, vertex_list(data, i)[1]);
    if (most <= index_reach || !prepare(data)) {
        if (planned_for == data) planned_for = nullptr;   // the original's own buffers are newer now
        return original_trees(method, nullptr, data);
    }
    const bool fresh = value(data, new_indices) != 0;
    if (fresh || value(data, new_vertices)) release_index_buffer();
    int result = 0, last_piece = 0;
    for (int i = 0; i < parts; ++i) for (int n = 0; n < plan[i].count; ++n) {
        const auto& piece = plan[i].pieces[n];
        auto* copy = piece_copy(n, data);
        for (int j = 0; j < parts; ++j) if (j != i) index_list(copy, j)[1] = 0;
        vertex_list(copy, i)[0] += piece.first_vertex * vertex_list(data, i)[5] * 4;
        vertex_list(copy, i)[1] = piece.vertices;
        index_list(copy, i)[1] = piece.indices;
        if (fresh) {
            const auto* index = reinterpret_cast<const std::uint16_t*>(index_list(data, i)[4]) + piece.first_index;
            renumbered.resize(static_cast<std::size_t>(piece.indices));
            std::transform(index, index + piece.indices, renumbered.begin(), [&](std::uint16_t old) {
                return static_cast<std::uint16_t>(old - static_cast<std::uint16_t>(piece.first_vertex));
            });
            index_list(copy, i)[4] = static_cast<int>(reinterpret_cast<std::uintptr_t>(renumbered.data()));
        }
        result = original_trees(method, nullptr, copy);
        value(data, last_tick) = value(copy, last_tick);
        last_piece = std::max(last_piece, n);
    }
    value(data, new_vertices) = value(data, new_indices) = 0;
    multiplayer_event_log::write(wood_log, "large_woods", "%d tree vertices in one view drawn in %d pieces", most, last_piece + 1);
    return result;
}

int __fastcall draw_shadows(void* method, void*, byte* data) {
    // Packets: positions, texture coordinates, colors; count at +0xc, data at +0x18. A fourth packet holds six indices per shadow.
    struct { int offset, size; } constexpr lists[]{{0x0c, 12}, {0x20, 8}, {0x28, 4}};
    std::array<byte*, 3> packet{};
    std::array<int, 3> start{};
    auto* indices = *reinterpret_cast<byte**>(data + 0x30);
    for (int i = 0; i < 3; ++i) {
        packet[i] = *reinterpret_cast<byte**>(data + lists[i].offset);
        if (!packet[i]) return original_shadows(method, nullptr, data);
        start[i] = value(packet[i], 0x18);
    }
    const int vertices = value(packet[0], 0xc);
    if (vertices <= buffer_vertices || vertices % 4 || !indices || value(indices, 0xc) != vertices / 4 * 6 ||
        value(packet[1], 0xc) != vertices || value(packet[2], 0xc) != vertices) return original_shadows(method, nullptr, data);
    int result = 0;
    for (int at = 0; at < vertices && !result; at += shadows_per_call * 4) {
        const int count = std::min(vertices - at, shadows_per_call * 4);
        for (int i = 0; i < 3; ++i) {
            value(packet[i], 0x18) = start[i] + at * lists[i].size;
            value(packet[i], 0xc) = count;
        }
        value(indices, 0xc) = count / 4 * 6;   // shadow n uses the first shadow's indices + 4n, so the first ones fit
        if (at) release_index_buffer();
        result = original_shadows(method, nullptr, data);
    }
    const int left = !result && (data[0x92] & 4) ? 0 : vertices;   // the original empties the lists on request
    for (int i = 0; i < 3; ++i) {
        value(packet[i], 0x18) = start[i];
        value(packet[i], 0xc) = left;
    }
    value(indices, 0xc) = left / 4 * 6;
    multiplayer_event_log::write(wood_log, "large_woods", "%d shadows in one view drawn in pieces of %d", vertices / 4, shadows_per_call);
    return result;
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Draw large woods in several pieces"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    plan = {};
    copies = {};
    planned_for = nullptr;
    wood_log.reset();
    return {
        {"large_woods_trees", 0x522350, {0x55, 0x8b, 0xec, 0x64, 0xa1, 0x00, 0x00, 0x00, 0x00}, HookKind::inline_hook,
         reinterpret_cast<void*>(draw_trees), reinterpret_cast<void**>(&original_trees)},
        {"large_woods_shadows", 0x523fd0, {0x55, 0x8b, 0xec, 0x6a, 0xff}, HookKind::inline_hook,
         reinterpret_cast<void*>(draw_shadows), reinterpret_cast<void**>(&original_shadows)},
    };
}
}
