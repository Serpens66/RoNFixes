#include "attempt.hpp"
#include "core/platform.hpp"
namespace rf::save_load {
thread_local Attempt* current=nullptr;
int invoke_with_attempt(void* setup, OpenSave original, bool enabled) {
    Attempt attempt{current,setup,0,nullptr,enabled?Phase::reading:Phase::inactive};
    current=&attempt;
    int result=0;
    // No C++ objects requiring destruction here. Finally also runs on native SEH unwind.
    __try {
        result=original(setup);
    } __finally {
        current=attempt.previous;
        if(attempt.phase==Phase::deferred)
            runtime_event("setupwin_save_load: pending mod transition discarded; native early exit");
    }
    return result;
}
}
