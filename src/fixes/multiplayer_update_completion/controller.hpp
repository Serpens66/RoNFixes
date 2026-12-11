#pragma once
#include "callback_bindings.hpp"
#include "lobby_epoch.hpp"
#include "pending_queue.hpp"
#include <map>

namespace rf::multiplayer_update_completion {
// Thread-bound orchestration. The native observer supplies verified snapshots;
// this class never reads native memory or invokes the game under its bookkeeping.
class Controller {
    struct Object {
        LobbyEpoch lobby;
        PendingQueue queue;
    };
public:
    struct Snapshot {
        std::uintptr_t handle;
        std::optional<std::uint32_t> member_version;
        std::uint64_t now;
    };
    struct Result {
        CallbackBindings::Status status{CallbackBindings::Status::unknown};
        PendingQueue::Claimed ready;
        PendingQueue::Token token{};
    };
    class Batch {
        friend class Controller;
        std::uintptr_t proxy_;
        std::shared_ptr<Object> owner_;
        std::vector<PendingQueue::Token> tokens_;
        Batch(std::uintptr_t proxy,std::shared_ptr<Object> owner,std::vector<PendingQueue::Token> tokens)
            :proxy_(proxy),owner_(std::move(owner)),tokens_(std::move(tokens)){}
    public:
        const std::vector<PendingQueue::Token>& tokens()const noexcept{return tokens_;}
    };
    class ClearTicket {
        friend class Controller;
        std::uintptr_t proxy_;
        std::shared_ptr<Object> owner_;
        LobbyEpoch::Attempt attempt_;
        ClearTicket(std::uintptr_t proxy,std::shared_ptr<Object> owner,LobbyEpoch::Attempt attempt)
            :proxy_(proxy),owner_(std::move(owner)),attempt_(std::move(attempt)){}
    };
    Controller():thread_(std::this_thread::get_id()){}
    Controller(const Controller&)=delete;
    Controller& operator=(const Controller&)=delete;
    void constructed(std::uintptr_t proxy) {
        check_thread();
        if(!proxy || objects_.contains(proxy))throw std::logic_error("duplicate proxy construction");
        objects_.emplace(proxy,std::make_shared<Object>());
    }
    LobbyEpoch::Attempt begin(std::uintptr_t proxy){return object(proxy)->lobby.begin_game();}
    bool returned(std::uintptr_t proxy,const LobbyEpoch::Attempt& attempt,std::int32_t status,std::uintptr_t handle){
        return object(proxy)->lobby.returned(attempt,status,handle);
    }
    void increment(std::uintptr_t proxy,std::uint32_t value){object(proxy)->lobby.increment(value);}
    void retire(std::uintptr_t proxy){object(proxy)->lobby.retire();}
    std::optional<ClearTicket> clearing(std::uintptr_t proxy,std::uintptr_t argument,std::uintptr_t native_handle){
        auto state=object(proxy);auto attempt=state->lobby.clearing(argument,native_handle);
        if(!attempt)return std::nullopt;
        return ClearTicket{proxy,state,*attempt};
    }
    void cleared(const ClearTicket& ticket,std::uint32_t native_after){
        auto state=object(ticket.proxy_);
        if(state!=ticket.owner_)throw std::logic_error("proxy replaced during clear");
        state->lobby.cleared_game(ticket.attempt_,native_after);
    }
    void destructed(std::uintptr_t proxy){
        auto state=object(proxy);state->lobby.retire();objects_.erase(proxy);
        // State owns private retained callbacks. Release after erasing the map so
        // a native destructor cannot discover this instance as still registered.
    }
    bool capture(std::uintptr_t callback,std::uintptr_t proxy,std::uint32_t expected){
        auto state=object(proxy);
        auto issued=state->lobby.issued();
        if(issued>=std::uint64_t{1}<<31 || issued!=expected)
            throw std::logic_error("unverified update version capture");
        return bindings_.capture(callback,proxy,state->lobby.current(),issued);
    }
    bool copy(std::uintptr_t from,std::uintptr_t to){check_thread();return bindings_.copy(from,to);}
    void destroyed_callback(std::uintptr_t callback){check_thread();bindings_.destroyed(callback);}
    CallbackBindings::Claim inspect(std::uintptr_t callback)const{check_thread();return bindings_.inspect(callback);}
    // Caller creates private ownership ONLY after inspect says accepted. No SDK
    // event is retained. A negative result does not require a member snapshot.
    Result complete(std::uintptr_t callback,std::int32_t dispatcher,std::optional<std::int32_t> sdk,
                    Snapshot snapshot,std::uint64_t deadline,std::int32_t timeout,CallbackOwner owner){
        check_thread();
        auto found=bindings_.inspect(callback);
        if(found.status!=CallbackBindings::Status::accepted)return {found.status,{}};
        auto state=object(found.ticket->proxy);
        auto observation=view(*state,snapshot);
        if(state->lobby.current()!=found.ticket->epoch)
            throw std::logic_error("active callback bound to different lobby");
        if(dispatcher>=0 && !sdk)throw std::invalid_argument("SDK result missing");
        auto token=state->queue.add(found.ticket->epoch,found.ticket->expected,deadline,timeout,std::move(owner));
        // No external code between queuing and claim. Aliases cannot enqueue twice.
        auto claim=bindings_.claim(callback);
        if(claim.status!=CallbackBindings::Status::accepted)
            throw std::logic_error("update claim changed without external call");
        return {claim.status,state->queue.completed(token,dispatcher,sdk,observation),token};
    }
    Batch pending(std::uintptr_t proxy){auto state=object(proxy);return {proxy,state,state->queue.snapshot()};}
    bool needs_snapshot(const Batch& batch,PendingQueue::Token token)const{
        check_thread();
        auto it=objects_.find(batch.proxy_);
        return it!=objects_.end() && it->second==batch.owner_ &&
            batch.owner_->queue.needs_snapshot(token,batch.owner_->lobby.current());
    }
    PendingQueue::Claimed poll(const Batch& batch,PendingQueue::Token token,Snapshot snapshot){
        check_thread();
        auto it=objects_.find(batch.proxy_);
        // Tokens are local to an instance. An old drain must not claim token 1
        // from a new Qloc allocated at the same address after receiver reentry.
        if(it==objects_.end() || it->second!=batch.owner_)return {};
        // Invalidation is decidable from our own state. Never require the new
        // lobby's handle/cache just to discard an old lobby's pending completion.
        if(!needs_snapshot(batch,token))
            return batch.owner_->queue.poll(token,{batch.owner_->lobby.current(),std::nullopt,snapshot.now});
        return batch.owner_->queue.poll(token,view(*batch.owner_,snapshot));
    }
    std::shared_ptr<Epoch> current(std::uintptr_t proxy){return object(proxy)->lobby.current();}
    std::uintptr_t handle(std::uintptr_t proxy){return object(proxy)->lobby.handle();}
private:
    static PendingQueue::Observation view(Object& state,Snapshot value){
        auto epoch=state.lobby.current();
        // Retired objects require no native snapshot at all.
        if(!epoch || !epoch->active())return {epoch,std::nullopt,value.now};
        if(!value.handle || value.handle!=state.lobby.handle())
            throw std::logic_error("native lobby handle changed without observed boundary");
        auto published=value.member_version?state.lobby.published(*value.member_version):std::nullopt;
        return {epoch,published,value.now};
    }
    std::shared_ptr<Object> object(std::uintptr_t proxy){
        check_thread();auto it=objects_.find(proxy);
        if(it==objects_.end())throw std::logic_error("unobserved proxy instance");
        return it->second;
    }
    void check_thread()const{
        if(std::this_thread::get_id()!=thread_)throw std::logic_error("update controller foreign thread");
    }
    const std::thread::id thread_;
    CallbackBindings bindings_;
    std::map<std::uintptr_t,std::shared_ptr<Object>> objects_;
};
}
