#pragma once
#include "fixes/multiplayer_start_attempt/native_strings.hpp"
#include <stdexcept>
#include <unordered_set>

namespace rf::multiplayer_update_completion {
// Read-only replica of the 2024 completion's self-member lookup (0x3597d..35a3b).
// Run on the owning game thread while native cache mutation is quiescent. Return
// only the copied version: nodes are replaced by AddMember and must not be kept.
// Missing member is normal; unreadable/cyclic data raises a distinct health error.
template<class Reader>
std::optional<std::uint32_t> member_version(std::uint32_t proxy, Reader&& read,
                                          std::size_t budget = 4096) {
    auto field = [](std::uint32_t base, std::uint32_t offset) {
        if (!base || base > UINT32_MAX-offset) throw std::runtime_error("invalid member address");
        return base+offset;
    };
    auto scalar = [&]<class T>(std::uint32_t base, std::uint32_t offset, T& value) {
        if (!budget--) throw std::runtime_error("member read budget exhausted");
        auto address = field(base, offset);
        if (address > UINT32_MAX-(sizeof(T)-1) || !read(address, &value, sizeof(T)))
            throw std::runtime_error("unreadable member cache");
    };
    auto word = [&](std::uint32_t base, std::uint32_t offset) {
        std::uint32_t value; scalar(base,offset,value); return value;
    };
    auto nil = [&](std::uint32_t node) {
        unsigned char value; scalar(node,0xd,value); return value != 0;
    };
    auto head = word(proxy,0x1b4);
    auto node = word(head,0);
    if (node == head) return std::nullopt;
    auto key = word(proxy,0x478);
    std::string self;
    for (std::uint32_t i=0;;++i) {
        char ch; scalar(key,i,ch);
        if (!ch) break;
        self.push_back(ch);
    }
    std::unordered_set<std::uint32_t> visited;
    while (node != head) {
        if (!visited.insert(node).second) throw std::runtime_error("cyclic member cache");
        auto id = multiplayer_start_attempt::read_native_string<char>(field(node,0x94),read,4096);
        if (!id) throw std::runtime_error("unreadable member identity");
        if (*id == self) return word(node,0xf4);
        auto next = word(node,8);
        if (nil(next)) {
            next = word(node,4);
            while (!nil(next) && node == word(next,8)) {
                node = next;
                next = word(next,4);
            }
            node = next;
        } else {
            node = next;
            auto left = word(node,0);
            while (!nil(left)) { node=left; left=word(node,0); }
        }
    }
    return std::nullopt;
}
}
