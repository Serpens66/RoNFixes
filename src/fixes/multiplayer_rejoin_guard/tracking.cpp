#include "tracking.hpp"
#include <windows.h>
namespace rf::multiplayer_rejoin_guard {
bool Connection::current() const noexcept {
    return owner==GetCurrentThreadId() && !retired && client.matches(reinterpret_cast<const std::uintptr_t*>(service+0x208));
}
bool Ticket::current() const noexcept {return connection && connection->current();}
bool Ticket::enter() noexcept {
    if(!current() || entered)return false;
    entered=true;return true;
}
bool Tracking::on_thread() const noexcept {return owner_ && owner_==GetCurrentThreadId();}
std::shared_ptr<Ticket> Tracking::root(std::uintptr_t callback,std::uintptr_t service) {
    if(!on_thread() || !callback || !service)return {};
    auto found=connections_.find(service);
    std::shared_ptr<Connection> connection=found==connections_.end()?nullptr:found->second;
    if(!connection || !connection->current()) {
        // A retired generation never becomes current through pointer reuse.
        if(connection)connection->retired=true;
        connection=std::make_shared<Connection>(service,owner_,client_vtable_);
        if(!connection->client.bind(reinterpret_cast<const std::uintptr_t*>(service+0x208)))return {};
        connections_[service]=connection;
    }
    auto ticket=std::make_shared<Ticket>();ticket->connection=std::move(connection);
    copies_[callback]=ticket;return ticket;
}
std::shared_ptr<Ticket> Tracking::child(std::uintptr_t callback,const std::shared_ptr<Ticket>& parent) {
    if(!on_thread() || !callback || !parent || !parent->current())return {};
    auto ticket=std::make_shared<Ticket>();ticket->connection=parent->connection;
    copies_[callback]=ticket;return ticket;
}
bool Tracking::copy(std::uintptr_t destination,std::uintptr_t source) {
    if(!on_thread() || !destination)return false;
    auto found=copies_.find(source);
    if(found==copies_.end())return false;
    // Copy/Move represents the same one-shot invocation, not a new attempt.
    auto ticket=found->second;copies_[destination]=std::move(ticket);return true;
}
std::shared_ptr<Ticket> Tracking::find(std::uintptr_t callback) const {
    if(!on_thread())return {};
    auto found=copies_.find(callback);return found==copies_.end()?nullptr:found->second;
}
bool Tracking::erase(std::uintptr_t callback) {
    if(!on_thread())return false;
    copies_.erase(callback);return true;
}
bool Tracking::retire(std::uintptr_t service) {
    if(!on_thread())return false;
    auto found=connections_.find(service);
    if(found!=connections_.end()){found->second->retired=true;connections_.erase(found);}
    return true;
}
}
