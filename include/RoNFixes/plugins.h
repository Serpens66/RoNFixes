#ifndef RONFIXES_PLUGINS_H
#define RONFIXES_PLUGINS_H

#include <stddef.h>
#include <stdint.h>

#define RONFIXES_GET_PLUGIN_V1_EXPORT "RoNFixesGetPluginV1"

/* The host and the strings below are valid only during the stage call. */
typedef struct RoNFixesPluginHostV1 {
    uint32_t size;
    const wchar_t* game_exe;
    const wchar_t* profile;
} RoNFixesPluginHostV1;

typedef uint32_t (__stdcall *RoNFixesPluginStageV1Fn)(const RoNFixesPluginHostV1* host);

typedef struct RoNFixesPluginV1 {
    uint32_t size;
    const char* id;
    const char* version;
    uint32_t network_mode;
    const char* exclusive_capability;
    const char* required_feature;
    RoNFixesPluginStageV1Fn prepare;
    RoNFixesPluginStageV1Fn start;
} RoNFixesPluginV1;

/* Export the undecorated name. The descriptor and its strings must remain
   valid for the process. DllMain and prepare must leave all game state intact.
   Both stages return zero for success. Initialize hooks in start and keep
   them alive until process exit. Any stage error aborts the managed launch. */
typedef const RoNFixesPluginV1* (__stdcall *RoNFixesGetPluginV1Fn)(void);

#endif
