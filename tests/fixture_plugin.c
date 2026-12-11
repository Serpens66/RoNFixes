#include <windows.h>
#include <RoNFixes/plugins.h>

#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")
#pragma comment(linker, "/EXPORT:RoNFixesFixturePluginStage=_RoNFixesFixturePluginStage@0")

static LONG phase;

static uint32_t __stdcall prepare(const RoNFixesPluginHostV1* host) {
    if (!host || host->size != sizeof(*host) || !host->game_exe || !host->profile)
        return ERROR_INVALID_PARAMETER;
    return InterlockedCompareExchange(&phase, 1, 0) == 0 ? 0 : ERROR_INVALID_STATE;
}

static uint32_t __stdcall start(const RoNFixesPluginHostV1* host) {
    (void)host;
    return InterlockedCompareExchange(&phase, 2, 1) == 1 ? 0 : ERROR_INVALID_STATE;
}

const RoNFixesPluginV1* __stdcall RoNFixesGetPluginV1(void) {
    static const RoNFixesPluginV1 data = {
        sizeof(RoNFixesPluginV1), "fixture_plugin", "1.0.0", 0, "farther_zoom", 0, prepare, start
    };
    return &data;
}

LONG __stdcall RoNFixesFixturePluginStage(void) {
    return InterlockedCompareExchange(&phase, 0, 0);
}
