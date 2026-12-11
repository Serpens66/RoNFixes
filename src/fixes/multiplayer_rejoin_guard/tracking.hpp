#pragma once
#include "fixes/multiplayer_creation_attempt/client_pin.hpp"
#include <memory>
#include <unordered_map>
namespace rf::multiplayer_rejoin_guard {
struct Connection {
    std::uintptr_t service;
    unsigned long owner;
    multiplayer_creation_attempt::ClientPin client;
    bool retired{};
    Connection(std::uintptr_t s,unsigned long thread,std::uintptr_t vtable)
        :service(s),owner(thread),client(thread,vtable){}
    bool current() const noexcept;
};
struct Ticket {
    std::shared_ptr<Connection> connection;
    bool entered{};
    bool current() const noexcept;
    bool enter() noexcept;
};
// The game callback owner thread serializes this registry. Active invocations
// retain their Ticket even if reentrant native disposal erases the last copy.
class Tracking {
public:
    Tracking(unsigned long owner,std::uintptr_t client_vtable):owner_(owner),client_vtable_(client_vtable){}
    std::shared_ptr<Ticket> root(std::uintptr_t callback,std::uintptr_t service);
    std::shared_ptr<Ticket> child(std::uintptr_t callback,const std::shared_ptr<Ticket>& parent);
    bool copy(std::uintptr_t destination,std::uintptr_t source);
    std::shared_ptr<Ticket> find(std::uintptr_t callback) const;
    bool erase(std::uintptr_t callback);
    bool retire(std::uintptr_t service);
private:
    bool on_thread() const noexcept;
    unsigned long owner_;
    std::uintptr_t client_vtable_;
    std::unordered_map<std::uintptr_t,std::shared_ptr<Connection>> connections_;
    std::unordered_map<std::uintptr_t,std::shared_ptr<Ticket>> copies_;
};
}
