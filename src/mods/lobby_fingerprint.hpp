#pragma once

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace rf::mods::lobby_fingerprint {

inline constexpr char property_key[] = "ronfixes_fp_v1";

struct Member {
    std::string id;
    std::optional<std::string> property;
};

struct View {
    std::string lobby;
    std::string owner;
    std::string local;
    std::string scope;
    std::string fingerprint;
    std::vector<Member> members;
};

enum class Status { unknown, pending, mismatch, matched };

struct ExchangeResult {
    Status status{Status::unknown};
    std::optional<std::string> desired_property;
    std::vector<std::string> awaiting;
    std::vector<std::string> mismatching;
};

class Exchange {
    struct Binding {
        std::string lobby;
        std::string owner;
        std::string local;
        std::string scope;
        std::vector<std::string> roster;
        bool operator==(const Binding&) const = default;
    };

    std::optional<Binding> binding_;
    std::string local_fingerprint_;
    std::string challenge_;
    std::set<std::string, std::less<>> retired_challenges_;

public:
    // Every property in the view is a readback from the current lobby cache.
    // Supplying a desired local property does not imply it has been published.
    // A matched result applies to this lobby roster. A game adapter must still
    // establish which of its actual participants correspond to those members.
    ExchangeResult poll(const View& view, const std::function<std::string()>& make_challenge);
    void reset() noexcept;
};

}
