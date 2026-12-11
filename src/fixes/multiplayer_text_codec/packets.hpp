#pragma once
#include "payload.hpp"

namespace rf::multiplayer_text_codec {
// Candidate only. Caller supplies slots left after reserved search properties.
// The size target is a packing heuristic, not a claimed service limit.
inline std::vector<std::string> encode_packets(std::span<const TextField> fields,
                                              std::size_t target_bytes,
                                              std::size_t available_slots) {
    if (!target_bytes) throw std::invalid_argument("Zero lobby packet target");
    if (available_slots < 2 || available_slots > 30)
        throw std::length_error("Insufficient lobby property slots");
    std::vector<std::string> packets;
    auto append = [&](std::string packet) {
        // Keep one slot for EOP before creating any native property arrays.
        if (packets.size() >= available_slots - 1)
            throw std::length_error("Lobby text exceeds property capacity");
        packets.push_back(std::move(packet));
    };
    if (fields.empty()) append(encode_payload({}));
    std::size_t first = 0;
    while (first < fields.size()) {
        std::size_t count = 1;
        auto packet = encode_payload(fields.subspan(first, count));
        while (first + count < fields.size()) {
            auto extended = encode_payload(fields.subspan(first, count + 1));
            if (extended.size() > target_bytes) break;
            packet = std::move(extended);
            ++count;
        }
        // Never cut a record/UTF-8 sequence to satisfy the heuristic.
        append(std::move(packet));
        first += count;
    }
    packets.emplace_back("EOP");
    return packets;
}

// Input is an already ordered, contiguous payload-property sequence, excluding
// reserved search fields. Views borrow packet storage. No native writes occur.
inline std::vector<TextField> decode_packets(std::span<const std::string_view> packets,
                                             std::size_t available_slots) {
    if (available_slots < 2 || available_slots > 30 || packets.size() > available_slots)
        throw std::length_error("Invalid lobby packet capacity");
    std::vector<TextField> fields;
    for (std::size_t i = 0; i < packets.size(); ++i) {
        if (packets[i] == "EOP") {
            if (!i) throw std::invalid_argument("Missing versioned lobby payload");
            // SDK updates can leave old higher-numbered properties in place.
            return fields;
        }
        auto part = decode_payload(packets[i]);
        fields.insert(fields.end(), part.begin(), part.end());
    }
    throw std::invalid_argument("Missing lobby packet terminator");
}
}
