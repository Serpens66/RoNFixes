#include "fixes/multiplayer_creation_attempt/rollback.hpp"
#include <iostream>
#include <stdexcept>
using namespace rf::multiplayer_creation_attempt;
void require(bool value) {if(!value)throw std::runtime_error("rollback ledger contract");}
Identity attempt(unsigned generation,unsigned handle) {
 auto p=std::make_shared<Attempt>(generation,1);if(handle)p->bind_handle(handle);return p;
}
int main() {
 try {
  RollbackLedger ledger;auto old=attempt(1,0x20000026);auto newer=attempt(2,old->handle());
  require(!ledger.bind_owner(attempt(3,0)) && !ledger.prepare(old,1));
  require(ledger.bind_owner(old) && ledger.prepare(old,1));
  require(!ledger.prepare(old,2) && !ledger.cleanup_candidate(1));
  require(ledger.submitted(1,0) && !ledger.submitted(1,0));
  // A long wait provides no completion evidence and must never authorize a retry.
  for(unsigned i=0;i<100;++i)require(!ledger.prepare(old,2) && !ledger.cleanup_candidate(1));
  require(!ledger.completed(999,old->handle()) && !ledger.completed(1,0) && !ledger.completed(1,0x20000046));
  require(ledger.completed(1,old->handle()) && ledger.cleanup_candidate(1)==old);
  require(ledger.bind_owner(newer)); // Reused numeric handle, different creation generation.
  require(!ledger.cleanup_candidate(1) && !ledger.acknowledge(1,old) && !ledger.bind_owner(old));
  require(ledger.prepare(newer,2));
  require(ledger.completed(2,newer->handle()) && !ledger.cleanup_candidate(2));
  require(ledger.submitted(2,0) && ledger.cleanup_candidate(2)==newer);
  require(!ledger.acknowledge(2,old) && ledger.acknowledge(2,newer));
  require(!ledger.cleanup_candidate(2) && !ledger.prepare(newer,3) && !ledger.bind_owner(newer));
  auto third=attempt(3,0x20000046);require(ledger.bind_owner(third));
  require(!ledger.prepare(third,1) && !ledger.prepare(third,2));
  require(ledger.prepare(third,3) && ledger.submitted(3,static_cast<std::int32_t>(0x80004005)));
  require(!ledger.completed(3,third->handle()) && !ledger.cleanup_candidate(3));
  require(ledger.prepare(third,4)); // Immediate rejection permits an explicit fresh request.
  std::weak_ptr<Attempt> retained=third;third.reset();require(!retained.expired());
  require(ledger.submitted(4,0) && ledger.completed(4,0x20000046));
  auto cleanup=ledger.cleanup_candidate(4);require(cleanup && cleanup->generation==3);
  require(ledger.acknowledge(4,cleanup));
  require(ledger.state(4)->cleaned && ledger.state(3)->submission==RollbackLedger::Submission::rejected);
  std::cout<<"PASS: no retry on pending leave, explicit retry after rejection, early/late completion, context tombstones, generation/handle reuse and retained ownership. No SDK or native cleanup executed.\n";
  return 0;
 } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
