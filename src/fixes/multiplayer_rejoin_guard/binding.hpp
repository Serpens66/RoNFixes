#pragma once
#include "module.hpp"
#include <stdexcept>
namespace rf::multiplayer_rejoin_guard {
// Declare before hook managers so failed installation removes hooks first.
class Binding {
public:
    Binding()=default;
    Binding(const Binding&)=delete;
    Binding& operator=(const Binding&)=delete;
    ~Binding(){if(connected_)connect_shared_observers(false);}
    void prepare(std::uintptr_t base){
        if(connected_)throw std::logic_error("Rejoin binding already prepared");
        // Late installation cannot reconstruct ownership of existing captures.
        if(*reinterpret_cast<const std::int32_t*>(base+0xc3a84)!=0)
            throw std::logic_error("Rejoin protection requires an unconstructed service");
        requests_=hooks_at(base);
        connect_shared_observers(true);connected_=true;
    }
    const std::vector<HookRequest>& hooks() const noexcept{return requests_;}
    void retain() noexcept{connected_=false;}
private:
    bool connected_{};
    std::vector<HookRequest> requests_;
};
}
