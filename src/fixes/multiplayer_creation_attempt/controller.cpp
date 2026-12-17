#include "controller.hpp"
#include <windows.h>
namespace rf::multiplayer_creation_attempt {
bool RollbackController::on_thread() const noexcept {return thread_ && GetCurrentThreadId()==thread_;}
bool RollbackController::bind(const Identity& attempt) {
    return on_thread() && !clearing_ && ledger_.bind_owner(attempt);
}
void RollbackController::retire_service(std::uintptr_t service) {
    if(on_thread())ledger_.retire_service(service);
}
void RollbackController::cache_cleared(const Identity& attempt) {
    if(!on_thread() || clearing_ || !attempt)return;
    for(auto& [context,request]:contexts_) {
        (void)context;
        if(request->attempt==attempt)request->native_cache_cleared=true;
    }
}
RollbackController::Event RollbackController::clear_if_ready(std::uintptr_t context,Context& request) {
    if(clearing_) return Event::failed;
    struct Guard {bool& value;Guard(bool& v):value(v){value=true;}~Guard(){value=false;}} guard(clearing_);
    auto proxy=reinterpret_cast<void*>(request.attempt->service+0x2c8);
    // A zero handle alone is insufficient: native Clear can throw after that store.
    // A confirmed clear is final. A later Join can reuse the same numeric
    // handle without installing a new Create owner in this ledger.
    if(request.native_cache_cleared && ledger_.cleanup_candidate(context)==request.attempt)
        return ledger_.acknowledge(context,request.attempt)?Event::cleared:Event::failed;
    switch(clear_completed(ledger_,context,proxy,clear_,thread_)) {
        case ClearResult::cleared:return Event::cleared;
        case ClearResult::not_ready: {
            auto state=ledger_.state(context);
            // Distinguish a superseded generation from a still pending request.
            return state && state->submission==RollbackLedger::Submission::accepted && state->completed && !state->cleaned
                ?Event::not_current:Event::recorded;
        }
        case ClearResult::wrong_thread:return Event::wrong_thread;
        case ClearResult::not_current:return Event::not_current;
        default:return Event::failed;
    }
}
RollbackController::Result RollbackController::request(const Identity& attempt,std::string id,std::string type) {
    if(!on_thread() || clearing_ || !leave_ || !clear_ || !attempt || !attempt->service || id.empty() || type.empty())return {Outcome::blocked};
    // A retained Attempt owns its identity, not the native service storage.
    if (!ledger_.owns_active(attempt)) return {Outcome::blocked};
    auto proxy=attempt->service+0x2c8;
    if(!attempt->handle() || *reinterpret_cast<const std::uintptr_t*>(proxy+0x46c)!=attempt->handle())return {Outcome::blocked};
    auto owned=std::make_unique<Context>(attempt,std::move(id),std::move(type));
    auto context=reinterpret_cast<std::uintptr_t>(owned.get());
    auto [position,inserted]=contexts_.emplace(context,std::move(owned));
    if(!inserted)return {Outcome::blocked};
    try {
        if(!ledger_.prepare(attempt,context)){contexts_.erase(context);return {Outcome::blocked};}
    }catch(...){contexts_.erase(context);throw;}
    // Keep a stable object reference: an immediate callback may rehash contexts_.
    auto& operation=*position->second;
    std::int32_t result;
    try {result=leave_(attempt->handle(),&operation.key,reinterpret_cast<void*>(context));}
    catch(...){return {Outcome::unknown,context};}
    if(!ledger_.submitted(context,result))return {Outcome::unknown,context,result};
    if(result<0)return {Outcome::rejected,context,result};
    auto event=clear_if_ready(context,operation);
    auto outcome=event==Event::cleared?Outcome::cleared:
                 event==Event::not_current?Outcome::not_current:
                 event==Event::failed?Outcome::cleanup_failed:Outcome::pending;
    return {outcome,context,result};
}
RollbackController::Event RollbackController::completed(std::uintptr_t context,std::uintptr_t handle,std::uintptr_t proxy) {
    if(!on_thread())return Event::wrong_thread;
    if(clearing_)return Event::failed;
    auto it=contexts_.find(context);
    if(it==contexts_.end() || (proxy && it->second->attempt->service+0x2c8!=proxy) || !ledger_.completed(context,handle))return Event::ignored;
    return clear_if_ready(context,*it->second);
}
}
