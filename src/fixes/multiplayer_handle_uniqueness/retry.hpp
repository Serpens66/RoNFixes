#pragma once
#include <cstdint>
namespace rf::multiplayer_handle_uniqueness {
// An error code alone is not evidence that this guard rejected the current call.
class CollisionAttempt {
public:
 CollisionAttempt(std::uintptr_t manager,std::uintptr_t caller):previous_(current_),manager_(manager),caller_(caller){current_=this;}
 ~CollisionAttempt(){current_=previous_;}
 CollisionAttempt(const CollisionAttempt&)=delete;
 CollisionAttempt& operator=(const CollisionAttempt&)=delete;
 static void rejected(std::uintptr_t manager,std::uintptr_t caller) noexcept {
  auto p=current_;if(p&&p->manager_==manager&&p->caller_==caller&&p->count_<2)++p->count_;
 }
 bool retry(std::uint32_t result) const noexcept{return result==0x800700b7u&&count_==1;}
private:
 inline static thread_local CollisionAttempt* current_{};
 CollisionAttempt* previous_;std::uintptr_t manager_,caller_;unsigned count_{};
};
inline constexpr unsigned maximum_attempts=64;
template<class Call> long retry_collision(std::uintptr_t manager,std::uintptr_t caller,Call&& call){
 for(unsigned attempt=0;;++attempt){
  CollisionAttempt scope(manager,caller);
  // The complete original producer returns only after its failed local object was cleaned up.
  const long result=call();
  if(!scope.retry(static_cast<std::uint32_t>(result))||attempt+1==maximum_attempts)return result;
 }
}
}
