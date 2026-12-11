#pragma once
#include <cstdint>
namespace rf::multiplayer_creation_attempt {
// EE2024 NetworkFSM control block only. Proxy must outlive every pin.
class ClientPin {
public:
    ClientPin(unsigned long owner_thread,std::uintptr_t expected_vtable)
        : thread_(owner_thread),vtable_(expected_vtable) {}
    ~ClientPin();
    ClientPin(const ClientPin&) = delete;
    ClientPin& operator=(const ClientPin&) = delete;
    // Caller owns the live service shared_ptr on owner_thread throughout bind/matches.
    bool bind(const std::uintptr_t* slot) noexcept;
    bool matches(const std::uintptr_t* slot) const noexcept;
private:
    bool on_thread() const noexcept;
    unsigned long thread_;
    std::uintptr_t vtable_,object_{},control_{};
};
}
