# Direct3D device loss diagnostics

Set `graphics_device_diagnostics=true` under `[plugins]` in the RoNFixes INI. For a diagnostic session with the ordinary game rules, start with a copy of `AllesAus.ini`. Pass the copy using the launcher's `--config` argument, or save it as `RoNFixes.ini` beside the portable launcher. Look for `graphics_device_diagnostics: active` in the launcher log. After the error, keep the line containing `removed_reason` and the Windows event logs from the same time if available. Set the switch to `false` and restart the game to stop recording.

The module records the first observed device-loss HRESULT in the covered calls for each primary renderer device. The UTC timestamp, thread, call site, HRESULT, device removal reason, and available stack addresses appear in the runtime log. The adapter identity and driver version are sampled when the device is created; DXGI may report the version as unavailable. Stack entries use module-relative addresses where possible. Coverage is limited to the call sites below. Diagnostics preserve the original COM result and the game's own error handling.

## EE June 2024 native contract

The launcher verifies the PE32 build of `riseofnations.exe` [as usual](Architecture.md). The renderer check compares `d3dgl.dll` SHA-256 `d1addb9096cf9dd0f8f7d54c8f1a80f19b22e58b92c9af4089689e1500f036da`, CodeView GUID `bd52ea04-7a13-4ba0-b95c-c7c0dce4a6f6`, and Age 1. When the host supports [the shared renderer lifecycle](https://github.com/Serpens66/RONModBase/blob/main/docs/Architecture.md#renderer-module-lifecycle), the diagnostics use its notifications and can coexist with other renderer consumers. On earlier hosts the diagnostics own the loader hooks directly.

The guarded mid-hook at executable RVA `0x14aec4` receives the module from EAX after the game's successful `LoadLibraryW` path and before factory resolution. The diagnostics install their renderer hooks after the identity check. A rejected renderer leaves the game running with a diagnostic message. The executable RVA `0x14abcd` detaches the diagnostics before `FreeLibrary`, after native renderer shutdown. Its EAX is the same module handle. Both load and unload hook guards include the relocated executable addresses.

| RVA | Guarded bytes | Contract |
| --- | --- | --- |
| `0x198b9` | `8B 06 8D 55 E0` | Successful device creation. ESI points to the output device pointer. Records adapter metadata and resets the per-device diagnostic state, including address reuse. |
| `0x347a1` | `FF 52 0C 89 45 98` | Index-buffer allocation. EDX holds the device vtable. |
| `0x52857` | `FF 50 14 89 85 44 FF FF FF` | Texture allocation. EAX holds the device vtable. |
| `0x52b74` | `FF 52 24 89 85 58 FF FF FF` | Texture render target view allocation. EDX holds the device vtable. |
| `0x232a7` | `FF B1 50 05 00 00` | Before the final two argument pushes for `Present`. EAX holds the swapchain vtable and stays live up to `0x232ae`. Both early returns bypass the hook. |
| `0x1bbcc` | `FF 51 34 85 C0` | Resize of the existing swapchain buffers. ECX holds the swapchain vtable. |

At each COM dispatch the adapter redirects the volatile vtable register for that instruction. The COM object keeps its own vtable. The wrapper receives the original x86 stdcall receiver and arguments, calls through the object's vtable once, and returns the original HRESULT to EAX. On a device-loss HRESULT, it queries the original device before returning to the game. Temporary COM references are released within that callback; the diagnostic state stores the device address as an identity without holding a reference. There is no hot removal while the game is running.

For driver-version semantics and the recovery protocol, see [IDXGIAdapter::CheckInterfaceSupport](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiadapter-checkinterfacesupport) and [Direct3D 11 device removal](https://learn.microsoft.com/en-us/windows/uwp/gaming/handling-device-lost-scenarios).
