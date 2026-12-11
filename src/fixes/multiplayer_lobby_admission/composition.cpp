#include "composition.hpp"
#include <algorithm>
#include <stdexcept>
namespace rf::multiplayer_lobby_admission {
namespace {
safetyhook::MidHookFn update_return{},admission_return{};
void joined(safetyhook::Context& context){
    update_return(context);
    admission_return(context);
}
}
void compose_join_return_hooks(std::vector<HookRequest>& hooks){
    auto update=std::find_if(hooks.begin(),hooks.end(),[](const auto& h){return h.name=="update_join_return";});
    auto admission=std::find_if(hooks.begin(),hooks.end(),[](const auto& h){return h.name=="admission_join_accepted";});
    if(update==hooks.end()||admission==hooks.end())throw std::invalid_argument("missing Join return consumer");
    const std::vector<std::uint8_t> expected{0x8b,0xf8,0x85,0xff,0x0f,0x89,0x11,0x01,0,0};
    for(auto* h:{&*update,&*admission})if(h->rva!=0x3313c||h->kind!=HookKind::mid_hook||h->expected!=expected||!h->destination||h->original_out)
        throw std::invalid_argument("unsupported Join return composition");
    // Both audited observers read the same native frame and preserve its context.
    update_return=reinterpret_cast<safetyhook::MidHookFn>(update->destination);
    admission_return=reinterpret_cast<safetyhook::MidHookFn>(admission->destination);
    update->name="admission_update_join_return";update->destination=reinterpret_cast<void*>(joined);
    if (!admission->feature_id.empty()) {
        if (!update->feature_id.empty()) update->feature_id += ", ";
        update->feature_id += admission->feature_id;
    }
    hooks.erase(admission);
}
}
