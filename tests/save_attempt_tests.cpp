#include "fixes/setupwin_save_load/attempt.hpp"
#include <windows.h>
#include <stdexcept>
#include <iostream>
using namespace rf::save_load;
static constexpr DWORD test_exception=0xe0123456;
static void require(bool value) { if(!value) throw std::runtime_error("attempt scope contract"); }
static int __fastcall inner(void* object,void*) {
    require(current && current->setup==object && current->previous);
    require(current->phase==Phase::inactive);
    return 17;
}
static int __fastcall outer(void* object,void*) {
    require(current && current->setup==object && !current->previous);
    auto own=current;
    own->phase=Phase::deferred; own->package=reinterpret_cast<void*>(0x1234);
    require(invoke_with_attempt(reinterpret_cast<void*>(2),reinterpret_cast<OpenSave>(inner),false)==17);
    require(current==own && current->phase==Phase::deferred);
    return 0;
}
static int __fastcall exceptional(void*,void*) { RaiseException(test_exception,0,0,nullptr); return 1; }
static bool seh_test() {
    __try { invoke_with_attempt(reinterpret_cast<void*>(3),reinterpret_cast<OpenSave>(exceptional),true); }
    __except(GetExceptionCode()==test_exception?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) { return current==nullptr; }
    return false;
}
int main() {
    try {
        require(invoke_with_attempt(reinterpret_cast<void*>(1),reinterpret_cast<OpenSave>(outer),true)==0);
        require(current==nullptr); require(seh_test());
        require(invoke_with_attempt(reinterpret_cast<void*>(1),reinterpret_cast<OpenSave>(outer),true)==0);
        require(current==nullptr);
        std::cout<<"PASS: nested native x86 calling convention, rejection discard, SEH unwind, repeated attempt\n";
        return 0;
    } catch(const std::exception& ex) { std::cerr<<ex.what()<<'\n'; return 1; }
}
