#include "cleanup.hpp"
#include <windows.h>
namespace rf::multiplayer_creation_attempt {
ClearResult clear_completed(RollbackLedger& ledger,std::uintptr_t context,void* proxy,
                            ClearLobby clear,unsigned long owner_thread) {
    if(!owner_thread || GetCurrentThreadId()!=owner_thread) return ClearResult::wrong_thread;
    auto candidate=ledger.cleanup_candidate(context);
    if(!candidate || !proxy || !clear) return ClearResult::not_ready;
    auto address=reinterpret_cast<std::uintptr_t>(proxy);
    if(candidate->service+0x2c8!=address) return ClearResult::not_current;
    auto current=reinterpret_cast<const std::uintptr_t*>(address+0x46c);
    if(!candidate->handle() || *current!=candidate->handle()) return ClearResult::not_current;
    try {clear(proxy,candidate->handle());}
    catch(...) {return ClearResult::clear_failed;}
    // A callee may retire the service. Revalidate authority before reading its fields again.
    if (ledger.cleanup_candidate(context) != candidate || *current || !ledger.acknowledge(context,candidate))
        return ClearResult::clear_failed;
    return ClearResult::cleared;
}
}
