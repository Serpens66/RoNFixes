#include "fixes/graphics_device_diagnostics/module.hpp"
#include "core/platform.hpp"
#include "fixes/plugin_support.hpp"
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <RoNFixes/feature_status.h>
#include <array>
#include <atomic>
#include <cstring>
#include <format>
#include <mutex>

namespace rf::graphics_device_diagnostics {
namespace {
using Microsoft::WRL::ComPtr;

struct DeviceRecord {
    ID3D11Device* identity{};
    DXGI_ADAPTER_DESC adapter{};
    bool has_adapter{};
    HRESULT driver_status{DXGI_ERROR_NOT_FOUND};
    LARGE_INTEGER driver{};
    bool reported{};
};

std::mutex device_mutex;
DeviceRecord primary_device;
IDXGISwapChain* last_unavailable_chain{};
std::atomic<std::uint32_t> binding_status{RF_FEATURE_NOT_READY};
// Native GraphSys loading and teardown are serialized on the game thread.
void* hook_host_context{};
decltype(RoNFixesPluginHostV1::install_late_hook_group) install_hooks{};
decltype(RoNFixesPluginHostV1::remove_late_hook_group) remove_hooks{};
HMODULE hooked_graphics{};

DeviceRecord identify(ID3D11Device* device) noexcept {
    DeviceRecord record{device};
    ComPtr<IDXGIDevice> dxgi_device;
    ComPtr<IDXGIAdapter> adapter;
    if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dxgi_device))) &&
        SUCCEEDED(dxgi_device->GetAdapter(&adapter))) {
        record.has_adapter = SUCCEEDED(adapter->GetDesc(&record.adapter));
        record.driver_status = adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &record.driver);
    }
    return record;
}

void on_device_created(safetyhook::Context& context) noexcept {
    // At the successful create_device target ESI points to Context::mD3DDevice.
    const auto device = *reinterpret_cast<ID3D11Device* const*>(context.esi);
    if (!device) return;
    try {
        const auto record = identify(device);
        std::scoped_lock lock(device_mutex);
        primary_device = record;
        last_unavailable_chain = nullptr;
    } catch (...) {
        runtime_event("graphics_device_diagnostics: adapter capture failed");
    }
}

std::string describe_stack(const std::array<void*, 24>& stack, USHORT depth) {
    std::string result;
    for (USHORT index = 0; index < depth; ++index) {
        const auto address = reinterpret_cast<std::uintptr_t>(stack[index]);
        HMODULE module{};
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(address), &module)) {
            const auto file = std::filesystem::path(module_path(module)).filename();
            result += std::format(" {}+0x{:X}", utf8(file.wstring()),
                                  address - reinterpret_cast<std::uintptr_t>(module));
        } else {
            result += std::format(" 0x{:X}", address);
        }
    }
    return result;
}

void record_failure(ID3D11Device* device, HRESULT result, std::string_view operation,
                    std::uint32_t site) noexcept {
    try {
        if (!device) {
            runtime_event(std::format("graphics_device_diagnostics: operation={} site=d3dgl.dll+0x{:X} "
                "hresult=0x{:08X} removed_reason=unavailable", operation, site, static_cast<std::uint32_t>(result)));
            return;
        }
        DeviceRecord record;
        {
            std::scoped_lock lock(device_mutex);
            // The audited sites use the primary renderer's device. Its successful creation
            // clears the report flag, even if D3D reuses the address of the previous device.
            if (primary_device.identity != device) primary_device = DeviceRecord{device};
            if (primary_device.reported) return;
            primary_device.reported = true;
            record = primary_device;
        }

        const HRESULT reason = device->GetDeviceRemovedReason();
        SYSTEMTIME utc{};
        GetSystemTime(&utc);
        std::array<void*, 24> stack{};
        const auto depth = CaptureStackBackTrace(1, static_cast<DWORD>(stack.size()), stack.data(), nullptr);

        std::string adapter = "adapter=unavailable";
        if (record.has_adapter) {
            adapter = std::format("adapter=\"{}\" vendor=0x{:04X} device=0x{:04X} luid={:08X}:{:08X}",
                utf8(record.adapter.Description), record.adapter.VendorId, record.adapter.DeviceId,
                static_cast<std::uint32_t>(record.adapter.AdapterLuid.HighPart), record.adapter.AdapterLuid.LowPart);
        }
        std::string driver = std::format("driver=unavailable(0x{:08X})",
                                         static_cast<std::uint32_t>(record.driver_status));
        if (SUCCEEDED(record.driver_status)) {
            const auto version = static_cast<std::uint64_t>(record.driver.QuadPart);
            driver = std::format("driver={}.{}.{}.{}", (version >> 48) & 0xFFFF,
                (version >> 32) & 0xFFFF, (version >> 16) & 0xFFFF, version & 0xFFFF);
        }

        runtime_event(std::format("graphics_device_diagnostics: {:04}-{:02}-{:02}T{:02}:{:02}:{:02}.{:03}Z "
            "thread={} operation={} site=d3dgl.dll+0x{:X} hresult=0x{:08X} removed_reason=0x{:08X} "
            "{} {} stack:{}",
            utc.wYear, utc.wMonth, utc.wDay, utc.wHour, utc.wMinute, utc.wSecond, utc.wMilliseconds,
            GetCurrentThreadId(), operation, site, static_cast<std::uint32_t>(result),
            static_cast<std::uint32_t>(reason), adapter, driver, describe_stack(stack, depth)));
    } catch (...) {
        runtime_event("graphics_device_diagnostics: device loss observed; diagnostic formatting failed");
    }
}

bool is_device_loss(HRESULT result) noexcept {
    return result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET ||
        result == DXGI_ERROR_DEVICE_HUNG || result == DXGI_ERROR_DRIVER_INTERNAL_ERROR;
}

void observe_swap_chain(IDXGISwapChain* chain, HRESULT result, std::string_view operation,
                        std::uint32_t site) noexcept {
    if (!is_device_loss(result)) return;
    ComPtr<ID3D11Device> device;
    chain->GetDevice(IID_PPV_ARGS(&device));
    if (!device) {
        try {
            std::scoped_lock lock(device_mutex);
            // A lost swapchain may reject GetDevice on every frame.
            if (last_unavailable_chain == chain) return;
            last_unavailable_chain = chain;
        } catch (...) {
            return;
        }
    }
    record_failure(device.Get(), result, operation, site);
}

HRESULT WINAPI create_index_buffer(ID3D11Device* device, const D3D11_BUFFER_DESC* description,
                                  const D3D11_SUBRESOURCE_DATA* initial, ID3D11Buffer** out) noexcept {
    const auto result = device->CreateBuffer(description, initial, out);
    if (is_device_loss(result)) record_failure(device, result, "CreateBuffer(index)", 0x347a1);
    return result;
}

HRESULT WINAPI create_texture(ID3D11Device* device, const D3D11_TEXTURE2D_DESC* description,
                             const D3D11_SUBRESOURCE_DATA* initial, ID3D11Texture2D** out) noexcept {
    const auto result = device->CreateTexture2D(description, initial, out);
    if (is_device_loss(result)) record_failure(device, result, "CreateTexture2D", 0x52857);
    return result;
}

HRESULT WINAPI create_render_target_view(ID3D11Device* device, ID3D11Resource* resource,
    const D3D11_RENDER_TARGET_VIEW_DESC* description, ID3D11RenderTargetView** out) noexcept {
    const auto result = device->CreateRenderTargetView(resource, description, out);
    if (is_device_loss(result)) record_failure(device, result, "CreateRenderTargetView(texture)", 0x52b74);
    return result;
}

HRESULT WINAPI present(IDXGISwapChain* chain, UINT interval, UINT flags) noexcept {
    const auto result = chain->Present(interval, flags);
    observe_swap_chain(chain, result, "Present", 0x232ae);
    return result;
}

HRESULT WINAPI resize_buffers(IDXGISwapChain* chain, UINT count, UINT width, UINT height,
                              DXGI_FORMAT format, UINT flags) noexcept {
    const auto result = chain->ResizeBuffers(count, width, height, format, flags);
    observe_swap_chain(chain, result, "ResizeBuffers", 0x1bbcc);
    return result;
}

// Substitute only the volatile register that holds the vtable for this one
// instruction. The COM object's vtable, receiver, arguments and HRESULT stay native.
template<std::size_t Slot, auto Callback, auto TableRegister>
void route_call(safetyhook::Context& context) noexcept {
    static const auto table = [] {
        std::array<std::uintptr_t, Slot + 1> entries{};
        entries[Slot] = reinterpret_cast<std::uintptr_t>(Callback);
        return entries;
    }();
    context.*TableRegister = reinterpret_cast<std::uintptr_t>(table.data());
}
void bind_graphics(HMODULE graphics, bool identity_prevalidated) noexcept {
    if (!graphics || hooked_graphics || !install_hooks) return;
    try {
        if (!identity_prevalidated) {
            const auto path = std::filesystem::path(module_path(graphics));
            const auto identity = inspect_binary(path);
            runtime_event("Graphics=" + utf8(path.wstring()) + " SHA256=" + identity.sha256 +
                " GUID=" + identity.guid + " age=" + std::to_string(identity.age));
            if (!supported(identity)) {
                renderer_loaded(graphics, false);
                return;
            }
        }

        const auto hooks = requests();
        std::vector<RoNFixesHookV1> views;
        views.reserve(hooks.size());
        for (const auto& request : hooks)
            views.push_back(plugin_support::hook(graphics, "graphics_device_diagnostics", request));
        if (install_hooks(hook_host_context, views.data(), static_cast<std::uint32_t>(views.size()))) {
            runtime_event("graphics_device_diagnostics: renderer hook installation failed");
            binding_status.store(RF_FEATURE_UNAVAILABLE, std::memory_order_release);
            return;
        }
        hooked_graphics = graphics;
        binding_status.store(RF_FEATURE_ACTIVE, std::memory_order_release);
        runtime_event("graphics_device_diagnostics: active");
    } catch (const std::exception& error) {
        runtime_event("graphics_device_diagnostics: renderer hook installation failed");
        runtime_event(error.what());
        binding_status.store(RF_FEATURE_UNAVAILABLE, std::memory_order_release);
    } catch (...) {
        runtime_event("graphics_device_diagnostics: renderer hook installation failed");
        binding_status.store(RF_FEATURE_UNAVAILABLE, std::memory_order_release);
    }
}

void on_legacy_loaded(safetyhook::Context& context) noexcept {
    bind_graphics(reinterpret_cast<HMODULE>(context.eax), false);
}

void on_legacy_closing(safetyhook::Context& context) noexcept {
    renderer_closing(reinterpret_cast<void*>(context.eax));
}
}

void renderer_loaded(void* module, bool identity_supported) noexcept {
    if (!module) return;
    if (identity_supported) {
        bind_graphics(static_cast<HMODULE>(module), true);
        return;
    }
    runtime_event("graphics_device_diagnostics: unsupported renderer identity");
    binding_status.store(RF_FEATURE_UNAVAILABLE, std::memory_order_release);
}

void renderer_closing(void* module) noexcept {
    if (!hooked_graphics || module != hooked_graphics) return;
    const auto graphics = hooked_graphics;
    hooked_graphics = nullptr;
    binding_status.store(RF_FEATURE_NOT_READY, std::memory_order_release);
    try {
        // GraphSys has finished its native renderer shutdown before reaching FreeLibrary.
        if (remove_hooks(hook_host_context, graphics)) {
            runtime_event("graphics_device_diagnostics: renderer hook removal failed before native unload");
            binding_status.store(RF_FEATURE_UNAVAILABLE, std::memory_order_release);
            return;
        }
        std::scoped_lock lock(device_mutex);
        primary_device = {};
        last_unavailable_chain = nullptr;
    } catch (...) {
        runtime_event("graphics_device_diagnostics: renderer hook removal failed before native unload");
        binding_status.store(RF_FEATURE_UNAVAILABLE, std::memory_order_release);
    }
}

bool supported(const BuildIdentity& identity) noexcept {
    return identity.machine == IMAGE_FILE_MACHINE_I386 &&
        identity.sha256 == "d1addb9096cf9dd0f8f7d54c8f1a80f19b22e58b92c9af4089689e1500f036da" &&
        identity.guid == "bd52ea04-7a13-4ba0-b95c-c7c0dce4a6f6" && identity.age == 1;
}

std::vector<HookRequest> requests() {
    using C = safetyhook::Context;
    constexpr auto mid = HookKind::mid_hook;
    return {
        {"device_created", 0x198b9, {0x8b, 0x06, 0x8d, 0x55, 0xe0}, mid,
            reinterpret_cast<void*>(on_device_created)},
        {"index_buffer", 0x347a1, {0xff, 0x52, 0x0c, 0x89, 0x45, 0x98}, mid,
            reinterpret_cast<void*>(route_call<3, create_index_buffer, &C::edx>)},
        {"texture", 0x52857, {0xff, 0x50, 0x14, 0x89, 0x85, 0x44, 0xff, 0xff, 0xff}, mid,
            reinterpret_cast<void*>(route_call<5, create_texture, &C::eax>)},
        {"texture_view", 0x52b74, {0xff, 0x52, 0x24, 0x89, 0x85, 0x58, 0xff, 0xff, 0xff}, mid,
            reinterpret_cast<void*>(route_call<9, create_render_target_view, &C::edx>)},
        // The early exits jump directly to the return after Present. Leave it intact.
        {"present", 0x232a7, {0xff, 0xb1, 0x50, 0x05, 0x00, 0x00}, mid,
            reinterpret_cast<void*>(route_call<8, present, &C::eax>)},
        {"resize_buffers", 0x1bbcc, {0xff, 0x51, 0x34, 0x85, 0xc0}, mid,
            reinterpret_cast<void*>(route_call<13, resize_buffers, &C::ecx>)},
    };
}

std::vector<HookRequest> loader_requests(std::uintptr_t executable) {
    std::vector<std::uint8_t> loaded{0x68, 0, 0, 0, 0};
    std::vector<std::uint8_t> closing{0x50, 0xff, 0x15, 0, 0, 0, 0};
    const auto export_name = executable + 0x767d30;
    const auto free_library_slot = executable + 0x6c50c4;
    std::memcpy(loaded.data() + 1, &export_name, sizeof export_name);
    std::memcpy(closing.data() + 3, &free_library_slot, sizeof free_library_slot);
    return {
        {"graphics_library_loaded", 0x14aec4, std::move(loaded), HookKind::mid_hook,
            reinterpret_cast<void*>(on_legacy_loaded)},
        {"graphics_library_unload", 0x14abcd, std::move(closing), HookKind::mid_hook,
            reinterpret_cast<void*>(on_legacy_closing)},
    };
}

std::uint32_t status() noexcept {
    return binding_status.load(std::memory_order_acquire);
}

void set_hook_host(void* context, decltype(RoNFixesPluginHostV1::install_late_hook_group) install,
                   decltype(RoNFixesPluginHostV1::remove_late_hook_group) remove) noexcept {
    hook_host_context = context;
    install_hooks = install;
    remove_hooks = remove;
}
}
