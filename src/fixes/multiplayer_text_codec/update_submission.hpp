#pragma once
#include <utility>
namespace rf::multiplayer_text_codec {
// Synchronous, thread-local candidate; not a service lifetime pin or runtime hook.
class UpdateSubmission {
public:
    explicit UpdateSubmission(void* dispatcher) noexcept
        : dispatcher_(dispatcher),previous_(current_) { current_=this; }
    ~UpdateSubmission(){close();}
    UpdateSubmission(const UpdateSubmission&)=delete;
    UpdateSubmission& operator=(const UpdateSubmission&)=delete;
    static void registered(void* dispatcher,void* token) noexcept {
        auto frame=current_;
        if(!frame||frame->dispatcher_!=dispatcher)return;
        if(frame->registered_||!token){frame->ambiguous_=true;return;}
        frame->registered_=true;frame->token_=token;
    }
    static void submitted(void* dispatcher) noexcept {
        if(current_&&current_->dispatcher_==dispatcher)current_->submitted_=true;
    }
    static void notifying(void* dispatcher) noexcept {
        if(current_&&current_->dispatcher_==dispatcher)current_->notifying_=true;
    }
    struct Failure {bool before_submission;void* token;};
    Failure finish_failed() noexcept {
        // Detach before cancellation or notification can re-enter an Update.
        if(!active_||current_!=this)return {false,nullptr};
        close();
        if(ambiguous_||submitted_||notifying_)return {false,nullptr};
        return {true,std::exchange(token_,nullptr)};
    }
    void* claim_failed_pre_submit() noexcept {return finish_failed().token;}

private:
    void close() noexcept {
        if(active_&&current_==this){current_=previous_;active_=false;}
    }
    void* dispatcher_{};void* token_{};UpdateSubmission* previous_{};
    bool active_=true,registered_=false,ambiguous_=false,submitted_=false,notifying_=false;
    inline static thread_local UpdateSubmission* current_{};
};
}
