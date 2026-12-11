#pragma once
#include "cleanup.hpp"
#include "observer.hpp"
#include <string>
namespace rf::multiplayer_creation_attempt {
using LeaveLobby = std::int32_t(__stdcall*)(std::uintptr_t,const EntityKey*,void*);
class RollbackController {
public:
    enum class Outcome { blocked, pending, rejected, cleared, not_current, cleanup_failed, unknown };
    enum class Event { ignored, recorded, cleared, not_current, failed, wrong_thread };
    struct Result { Outcome outcome; std::uintptr_t context{}; std::int32_t result{}; };
    RollbackController(unsigned long owner_thread,LeaveLobby leave,ClearLobby clear)
        : thread_(owner_thread),leave_(leave),clear_(clear) {}
    // Destroy only after the SDK can no longer deliver events for these contexts.
    bool bind(const Identity& attempt);
    void retire_service(std::uintptr_t service);
    void cache_cleared(const Identity& attempt);
    Result request(const Identity& attempt,std::string entity_id,std::string entity_type);
    Event completed(std::uintptr_t context,std::uintptr_t handle,std::uintptr_t proxy = 0);
private:
    struct Context {
        Identity attempt;
        std::string id,type;
        EntityKey key;
        bool native_cache_cleared{};
        Context(Identity identity,std::string entity_id,std::string entity_type)
            : attempt(std::move(identity)),id(std::move(entity_id)),type(std::move(entity_type)),key{id.c_str(),type.c_str()} {}
    };
    bool on_thread() const noexcept;
    Event clear_if_ready(std::uintptr_t context,Context& request);
    unsigned long thread_;
    LeaveLobby leave_;
    ClearLobby clear_;
    bool clearing_{};
    RollbackLedger ledger_;
    std::unordered_map<std::uintptr_t,std::unique_ptr<Context>> contexts_;
};
}
