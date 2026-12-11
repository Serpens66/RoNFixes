#include "rollback.hpp"
namespace rf::multiplayer_creation_attempt {
bool RollbackLedger::owns(const Identity& attempt) const {
    if(!attempt) return false;
    auto it=owners_.find(attempt->service);
    return it!=owners_.end() && it->second==attempt;
}
bool RollbackLedger::bind_owner(const Identity& attempt) {
    if(!attempt || !attempt->generation || !attempt->service || !attempt->handle()) return false;
    std::lock_guard lock(mutex_);
    auto [generation,inserted]=newest_generation_.try_emplace(attempt->service,0);
    (void)inserted;
    if(generation->second>=attempt->generation && !owns(attempt)) return false;
    owners_.insert_or_assign(attempt->service,attempt);
    generation->second=attempt->generation;
    return true;
}
void RollbackLedger::retire_service(std::uintptr_t service) {
    std::lock_guard lock(mutex_);
    // Retain generations and context reservations; only revoke cleanup authority.
    owners_.erase(service);
}
bool RollbackLedger::owns_active(const Identity& attempt) const {
    std::lock_guard lock(mutex_);
    return owns(attempt);
}
bool RollbackLedger::prepare(const Identity& attempt,std::uintptr_t context) {
    if(!context || !attempt || !attempt->handle()) return false;
    std::lock_guard lock(mutex_);
    if(!owns(attempt) || requests_.contains(context)) return false;
    for(const auto& [key,request]:requests_) {
        (void)key;
        if(request.attempt==attempt && request.state.submission!=Submission::rejected) return false;
    }
    requests_.emplace(context,Request{attempt});
    return true;
}
bool RollbackLedger::submitted(std::uintptr_t context,std::int32_t result) {
    std::lock_guard lock(mutex_);
    auto it=requests_.find(context);
    if(it==requests_.end() || it->second.state.submission!=Submission::submitting) return false;
    auto& state=it->second.state;
    state.result=result;
    state.submission=result<0?Submission::rejected:Submission::accepted;
    return true;
}
bool RollbackLedger::completed(std::uintptr_t context,std::uintptr_t handle) {
    std::lock_guard lock(mutex_);
    auto it=requests_.find(context);
    if(it==requests_.end() || !handle || it->second.attempt->handle()!=handle
       || it->second.state.submission==Submission::rejected) return false;
    it->second.state.completed=true;
    return true;
}
std::optional<RollbackLedger::State> RollbackLedger::state(std::uintptr_t context) const {
    std::lock_guard lock(mutex_);
    auto it=requests_.find(context);
    return it==requests_.end()?std::nullopt:std::optional<State>{it->second.state};
}
Identity RollbackLedger::cleanup_candidate(std::uintptr_t context) const {
    std::lock_guard lock(mutex_);
    auto it=requests_.find(context);
    if(it==requests_.end()) return {};
    const auto& r=it->second;
    if(r.state.submission!=Submission::accepted || !r.state.completed || r.state.cleaned || !owns(r.attempt)) return {};
    return r.attempt;
}
bool RollbackLedger::acknowledge(std::uintptr_t context,const Identity& cleaned) {
    std::lock_guard lock(mutex_);
    auto it=requests_.find(context);
    if(it==requests_.end()) return false;
    auto& r=it->second;
    if(!cleaned || r.attempt!=cleaned || !owns(cleaned) || r.state.submission!=Submission::accepted
       || !r.state.completed || r.state.cleaned) return false;
    r.state.cleaned=true;
    owners_.erase(cleaned->service);
    return true;
}
}
