#pragma once
#include "native.hpp"
#include "native_access.hpp"
#include "controller.hpp"
#include "fixes/multiplayer_creation_attempt/native.hpp"
#include "core/health.hpp"

namespace rf::multiplayer_update_completion {
class Observer final:public NativeObserver,public multiplayer_creation_attempt::ClearBoundaryObserver {
public:
    using Retain=CallbackOwner(*)(void*);
    using Clock=std::uint64_t(*)();
    using Sink=void(*)(std::string_view)noexcept;
    static std::uint64_t system_clock(){return GetTickCount64();}
    Observer(std::uint32_t base,Retain retain=retain_native,Clock clock=system_clock,Sink sink=rf::runtime_event)
        :access_(base),retain_(retain),clock_(clock),sink_(sink){if(!retain||!clock)throw std::invalid_argument("missing update services");}
    bool healthy()const noexcept{return healthy_.load();}
    // Read-only lifetime ticket; callers cannot revive or invalidate the epoch.
    // Uses the existing thread/health gate and requires the recorded lobby handle.
    std::shared_ptr<const Epoch> epoch(std::uint32_t proxy,std::uintptr_t handle)noexcept{
        std::shared_ptr<const Epoch> result;
        guard("epoch",[&]{
            auto value=state().current(proxy);
            if(handle&&state().handle(proxy)==handle&&value&&value->active())result=std::move(value);
        });return result;
    }
    void constructed(std::uint32_t proxy)noexcept{
        guard("constructed",[&]{
            if(!controller_)controller_=std::make_unique<Controller>();
            if(access_.handle(proxy)||NativeAccess::field<std::uint32_t>(proxy,0x474))
                throw std::logic_error("update observer requires fresh proxy");
            controller_->constructed(proxy);
            trace("constructed",proxy);
        },true);
    }
    std::optional<LobbyEpoch::Attempt> begin(std::uint32_t proxy)noexcept{
        std::optional<LobbyEpoch::Attempt> result;
        guard("begin",[&]{result=state().begin(proxy);});return result;
    }
    void returned(std::uint32_t proxy,const LobbyEpoch::Attempt& attempt,std::int32_t result)noexcept{
        guard("returned",[&]{state().returned(proxy,attempt,result,access_.handle(proxy));});
    }
    void incremented(std::uint32_t proxy)noexcept{
        guard("incremented",[&]{state().increment(proxy,NativeAccess::field<std::uint32_t>(proxy,0x474));});
    }
    void began_frame(std::uint32_t frame,std::uint32_t proxy)noexcept{
        guard("began_frame",[&]{
            auto attempt=state().begin(proxy);
            state().increment(proxy,NativeAccess::field<std::uint32_t>(proxy,0x474));
            // Reuse after a native exception is a new invocation of this frame.
            frames_.insert_or_assign(frame,Frame{proxy,std::move(attempt)});
            trace("begin",proxy);
        });
    }
    void returned_frame(std::uint32_t frame,std::int32_t result)noexcept{
        guard("returned_frame",[&]{
            auto entry=frames_.extract(frame);
            if(entry.empty())throw std::logic_error("unobserved lobby API frame");
            auto& value=entry.mapped();
            if(value.attempt.epoch!=state().current(value.proxy)||!value.attempt.epoch->active())return;
            state().returned(value.proxy,value.attempt,result,access_.handle(value.proxy));
            trace("returned",value.proxy,0,0,{},result);
        });
    }
    void retiring(std::uint32_t proxy)noexcept{guard("retiring",[&]{state().retire(proxy);trace("retire",proxy);});}
    void service_retiring(std::uintptr_t service)noexcept override{retiring(service+0x2c8);}
    void destructed(std::uint32_t proxy)noexcept{guard("destructed",[&]{
        std::erase_if(frames_,[&](const auto& item){return item.second.proxy==proxy;});
        state().destructed(proxy);
    });}
    void captured(void* callback)noexcept override{
        guard("captured",[&]{auto c=access_.capture(callback);
            if(c.chat||!state().capture(address(callback),c.proxy,c.expected))throw std::logic_error("unbound update capture");});
    }
    void copied(void* from,void* to)noexcept override{
        guard("copied",[&]{if(!state().copy(address(from),address(to)))throw std::logic_error("unknown update copy");});
    }
    void destroying(void* callback)noexcept override{guard("destroying",[&]{state().destroyed_callback(address(callback));});}
    bool completion(void* callback,void** event,std::int32_t* result)override{
        bool consumed=false;PendingQueue::Claimed ready;
        guard("completion",[&]{
            auto identity=state().inspect(address(callback));
            if(identity.status==CallbackBindings::Status::unknown)throw std::logic_error("unknown update completion");
            if(identity.status!=CallbackBindings::Status::accepted){
                trace(identity.status==CallbackBindings::Status::stale?"stale":"duplicate",
                    static_cast<std::uint32_t>(identity.ticket->proxy));consumed=true;return;
            }
            const auto proxy=static_cast<std::uint32_t>(identity.ticket->proxy);
            const auto expected_handle=static_cast<std::uint32_t>(state().handle(proxy));
            auto value=access_.completion(event,result,expected_handle);
            const auto now=clock_();
            if(now>UINT64_MAX-15000)throw std::overflow_error("update deadline overflow");
            Controller::Snapshot snapshot{access_.handle(proxy),std::nullopt,now};
            if(value.dispatcher>=0&&*value.sdk>=0)snapshot.member_version=access_.version(proxy);
            auto owner=retain_(callback);
            // A native clone may call other hooks. Recheck our own identity before
            // touching the native flag, and never reset that flag on later polls.
            identity=state().inspect(address(callback));
            if(identity.status!=CallbackBindings::Status::accepted){consumed=true;return;}
            if(snapshot.handle!=expected_handle)throw std::logic_error("update handle changed");
            access_.clear_pending(proxy,expected_handle);
            auto completed=state().complete(address(callback),value.dispatcher,value.sdk,snapshot,now+15000,
                static_cast<std::int32_t>(0x80040201u),std::move(owner));
            trace(completed.ready?"completion_deliver":"completion_wait",proxy,completed.token,
                identity.ticket->expected,snapshot.member_version,
                completed.ready?completed.ready->decision.result:value.dispatcher,value.sdk);
            ready=std::move(completed.ready);consumed=true;
        });
        deliver(std::move(ready));return consumed;
    }
    void after_update(void* native_proxy)override{
        const auto proxy=address(native_proxy);std::optional<Controller::Batch> batch;
        if(!guard("drain_begin",[&]{batch=state().pending(proxy);}))return;
        for(auto token:batch->tokens()){
            PendingQueue::Claimed ready;
            if(!guard("drain",[&]{
                Controller::Snapshot snapshot{0,std::nullopt,clock_()};
                if(state().needs_snapshot(*batch,token)){snapshot.handle=access_.handle(proxy);snapshot.member_version=access_.version(proxy);}
                ready=state().poll(*batch,token,snapshot);
                if(ready)trace(ready->decision.action==Action::deliver?"poll_deliver":"poll_discard",
                    proxy,token,0,snapshot.member_version,ready->decision.result);
            }))return;
            deliver(std::move(ready)); // Native receiver exceptions stay outside guard.
        }
    }
    std::uint64_t clearing(std::uintptr_t proxy,std::uintptr_t handle)noexcept override{
        std::uint64_t cookie=0;
        guard("clearing",[&]{
            auto ticket=state().clearing(proxy,handle,access_.handle(static_cast<std::uint32_t>(proxy)));
            if(!ticket)return;
            if(next_clear_==UINT64_MAX)throw std::overflow_error("clear cookies exhausted");
            cookie=++next_clear_;clears_.emplace(cookie,Clear{static_cast<std::uint32_t>(proxy),std::move(*ticket)});
            trace("clear",static_cast<std::uint32_t>(proxy));
        });return cookie;
    }
    void finished(std::uint64_t cookie,bool completed)noexcept override{
        if(!cookie)return;
        guard("cleared",[&]{
            auto node=clears_.extract(cookie);if(node.empty())throw std::logic_error("unknown clear return");
            if(completed)state().cleared(node.mapped().ticket,NativeAccess::field<std::uint32_t>(node.mapped().proxy,0x474));
        });
    }
private:
    // Fixed-size transition records only: no frame-by-frame waiting messages,
    // player names, lobby IDs or additional native reads for logging.
    void trace(const char* phase,std::uint32_t proxy,std::uint64_t token=0,std::uint64_t expected=0,
               std::optional<std::uint32_t> observed={},std::int32_t result=0,
               std::optional<std::int32_t> sdk={})noexcept{
        if(!sink_||trace_count_>4096)return;
        const auto error=GetLastError();
        if(trace_count_++==4096)sink_("mp_update: trace_limit=4096");
        else {
            char message[384]{};
            std::snprintf(message,sizeof(message),
                "mp_update: seq=%u phase=%s proxy=%08x token=%llu expected=%llu observed_present=%u observed=%u result=%08x sdk_present=%u sdk=%08x",
                trace_count_,phase,proxy,static_cast<unsigned long long>(token),static_cast<unsigned long long>(expected),
                observed.has_value()?1u:0u,observed.value_or(0),static_cast<unsigned>(result),
                sdk.has_value()?1u:0u,static_cast<unsigned>(sdk.value_or(0)));
            sink_(message);
        }
        SetLastError(error);
    }
    struct Frame{std::uint32_t proxy;LobbyEpoch::Attempt attempt;};
    struct Clear{std::uint32_t proxy;Controller::ClearTicket ticket;};
    static std::uint32_t address(void* p){return reinterpret_cast<std::uint32_t>(p);}
    Controller& state(){if(!controller_)throw std::logic_error("update observer not bound");return *controller_;}
    template<class F>bool guard(const char* operation,F function,bool may_bind=false)noexcept{
        if(!healthy_.load())return false;
        try{
            auto thread=GetCurrentThreadId();DWORD expected=0;
            if(may_bind)thread_.compare_exchange_strong(expected,thread);
            if(thread_.load()!=thread)throw std::logic_error("update observer foreign thread");
            function();return true;
        }catch(...){rf::latch_runtime_failure(healthy_,"update_completion",operation);return false;}
    }
    void deliver(PendingQueue::Claimed ready){
        if(ready&&ready->decision.action==Action::deliver)access_.deliver(ready->callback.get(),ready->decision.result);
    }
    NativeAccess access_;Retain retain_;Clock clock_;Sink sink_;unsigned trace_count_{};
    std::atomic<bool> healthy_{true};std::atomic<DWORD> thread_{};
    std::unique_ptr<Controller> controller_;
    std::uint64_t next_clear_{};std::map<std::uint64_t,Clear> clears_;
    std::map<std::uint32_t,Frame> frames_;
};
}
