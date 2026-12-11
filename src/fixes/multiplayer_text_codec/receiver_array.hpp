#pragma once
#include <type_traits>
#include <utility>

namespace rf::multiplayer_text_codec {
// Only for caller-owned values arrays. Success leaves ownership with vanilla's
// normal delete[]; failure releases it before the original frame unwinds.
// Search-result inputs are borrowed and must never use this adapter.
template<class Release, class Operation>
decltype(auto) with_receiver_array(void* values, Release release, Operation&& operation) {
    static_assert(std::is_nothrow_invocable_v<Release, void*>);
    try { return std::forward<Operation>(operation)(); }
    catch (...) { release(values); throw; }
}
}
