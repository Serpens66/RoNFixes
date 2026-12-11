#pragma once
#include "registry.hpp"
namespace rf::multiplayer_creation_attempt {
struct EntityKey { const char* id; const char* type; };
class CreationObserver {
public:
    virtual ~CreationObserver() = default;
    virtual void started(const Identity&) noexcept {}
    virtual void retiring(std::uintptr_t) noexcept {}
    virtual bool accepts(const Identity& attempt) noexcept = 0;
    virtual Identity clearing(std::uintptr_t proxy,std::uintptr_t handle) noexcept = 0;
    virtual void cleared(const Identity& attempt) noexcept = 0;
    virtual void network_bound(const Identity& attempt,const std::uintptr_t* slot) noexcept = 0;
    virtual void bound(const Identity& attempt,const EntityKey* key) noexcept = 0;
    virtual void pf_failed(const Identity& attempt,std::int32_t result) noexcept = 0;
    virtual void client_failed(const Identity& attempt) noexcept = 0;
    virtual void party_failed(const Identity& attempt) noexcept = 0;
    virtual void update_failed(const Identity& attempt,std::int32_t result) noexcept = 0;
    virtual void event(std::uintptr_t proxy,const std::uintptr_t* change) noexcept = 0;
};
}
