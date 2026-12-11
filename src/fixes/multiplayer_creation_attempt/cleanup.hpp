#pragma once
#include "rollback.hpp"
namespace rf::multiplayer_creation_attempt {
using ClearLobby = void(__thiscall*)(void*,std::uintptr_t);
enum class ClearResult { cleared, not_ready, wrong_thread, not_current, clear_failed };
// Caller serializes owner binding, completion and this operation on owner_thread.
ClearResult clear_completed(RollbackLedger& ledger,std::uintptr_t context,void* proxy,
                            ClearLobby clear,unsigned long owner_thread);
}
